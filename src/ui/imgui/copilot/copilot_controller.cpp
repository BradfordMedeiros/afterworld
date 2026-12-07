#include "copilot_controller.h"

#include "../../../../../ModEngine/src/cscript/cscript_binding.h"
#include "../../../../../ModEngine/src/cvm/tinycc_compiler.h"
#include "../../../../../ModEngine/src/cvm/script_runtime.h"
#include "../../../../../ModEngine/src/cvm/script_start.h"
#include "../../../../../ModEngine/src/package.h"

#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstring>
#include <filesystem>
#include <fcntl.h>
#include <functional>
#include <iostream>
#include <poll.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>

extern char** environ;
extern CustomApiBindings* gameapi;

namespace {

constexpr std::size_t maxQueuedBytes = 2 * 1024 * 1024;
constexpr std::size_t maxLineBytes = 1024 * 1024;

void nonblocking(int fd) {
  const int flags = fcntl(fd, F_GETFL);
  if (flags != -1) {
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
  }
}

void copilotProcessPost(CopilotProcess& process, bool error, std::string text) {
  std::lock_guard<std::mutex> lock(process.mutex);
  if (process.messageBytes + text.size() > maxQueuedBytes || process.messages.size() >= 8192) {
    process.stopping = true;
    if (process.messages.empty() ||
        process.messages.back().text != "Copilot output limit exceeded") {
      process.messages.push_back({true, "Copilot output limit exceeded"});
    }
    return;
  }
  process.messageBytes += text.size();
  process.messages.push_back({error, std::move(text)});
}

void copilotProcessWork(CopilotProcess& process, int input, int output, int errors, int pid) {
  std::string outBuffer, errBuffer, pending;
  std::size_t sent = 0;
  bool outputOpen = true, errorsOpen = true;
  int status = 0;
  bool exited = false;
  std::chrono::steady_clock::time_point drainUntil;
  while (!process.stopping) {
    {
      std::lock_guard<std::mutex> lock(process.mutex);
      if (pending.empty() && !process.outgoing.empty()) {
        pending = std::move(process.outgoing.front());
        process.outgoing.pop_front();
        process.queuedBytes -= pending.size();
        sent = 0;
      }
    }
    pollfd fds[] = {{exited ? -1 : input, static_cast<short>(pending.empty() ? 0 : POLLOUT), 0},
                    {outputOpen ? output : -1, POLLIN, 0},
                    {errorsOpen ? errors : -1, POLLIN, 0}};
    if (poll(fds, 3, 100) < 0 && errno != EINTR) {
      copilotProcessPost(process, true, std::string("Copilot I/O failed: ") + std::strerror(errno));
      break;
    }
    if (fds[0].revents & POLLOUT) {
      const auto count = ::send(input, pending.data() + sent, pending.size() - sent, MSG_NOSIGNAL);
      if (count > 0) {
        sent += static_cast<std::size_t>(count);
        if (sent == pending.size()) {
          pending.clear();
        }
      } else if (count < 0 && errno != EINTR && errno != EAGAIN) {
        copilotProcessPost(process, true, "Copilot input closed");
        break;
      }
    }
    if (!pending.empty() && (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL))) {
      copilotProcessPost(process, true, "Copilot input closed");
      break;
    }
    for (int index = 1; index <= 2; ++index) {
      if (!(fds[index].revents & (POLLIN | POLLHUP | POLLERR))) {
        continue;
      }
      auto& buffer = index == 1 ? outBuffer : errBuffer;
      char bytes[4096];
      const auto count = read(fds[index].fd, bytes, sizeof(bytes));
      if (count > 0) {
        buffer.append(bytes, static_cast<std::size_t>(count));
        if (buffer.size() > maxLineBytes) {
          copilotProcessPost(process, true, "Copilot message exceeds the size limit");
          process.stopping = true;
          break;
        }
        std::size_t newline;
        while ((newline = buffer.find('\n')) != std::string::npos) {
          copilotProcessPost(process, index == 2, buffer.substr(0, newline));
          buffer.erase(0, newline + 1);
        }
      } else if (count == 0) {
        if (!buffer.empty()) {
          copilotProcessPost(process, index == 2, std::move(buffer));
        }
        if (index == 1) {
          outputOpen = false;
        } else {
          errorsOpen = false;
        }
      } else if (errno != EINTR && errno != EAGAIN) {
        copilotProcessPost(process, true,
                           std::string("Copilot output read failed: ") +
                               std::strerror(errno));
        process.stopping = true;
        break;
      }
    }
    if (!exited) {
      const auto waited = waitpid(pid, &status, WNOHANG);
      if (waited == pid || (waited < 0 && errno == ECHILD)) {
        exited = true;
        drainUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
      } else if (waited < 0 && errno != EINTR) {
        copilotProcessPost(process, true, std::string("Could not wait for Copilot: ") + std::strerror(errno));
        break;
      }
    }
    if (exited && ((!outputOpen && !errorsOpen) ||
                   std::chrono::steady_clock::now() >= drainUntil)) {
      break;
    }
  }
  close(input);
  close(output);
  close(errors);
  if (!exited) {
    kill(pid, SIGTERM);
    for (int i = 0; i < 20; ++i) {
      const auto waited = waitpid(pid, &status, WNOHANG);
      if (waited == pid || (waited < 0 && errno == ECHILD)) {
        exited = true;
        break;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
    if (!exited) {
      kill(pid, SIGKILL);
      while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    }
  }
  if (!process.stopping) {
    copilotProcessPost(process, true, "Copilot CLI exited");
  }
  process.running = false;
}

}

namespace {
constexpr std::size_t maxTranscript = 256 * 1024;
constexpr std::size_t maxScript = 64 * 1024;
std::map<std::string, std::string> llmFacts;

struct CopilotProcessRead {
  std::deque<CopilotProcess::Message> messages;
  bool running;
};

bool sendCopilotProcess(CopilotProcess& process, std::string line);

const std::string& copilotInstructions() {
  static const std::string instructions =
      readFileOrPackage("../afterworld/data/config/llm_instructions.txt");
  return instructions;
}

std::string serialize(const rapidjson::Value& value) {
  rapidjson::StringBuffer buffer;
  rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
  value.Accept(writer);
  return std::string(buffer.GetString(), buffer.GetSize());
}

std::string formatLLMFacts() {
  if (llmFacts.empty()) {
    return {};
  }

  rapidjson::Document document(rapidjson::kObjectType);
  auto& allocator = document.GetAllocator();
  for (const auto& fact : llmFacts) {
    rapidjson::Value key;
    key.SetString(fact.first.data(), static_cast<rapidjson::SizeType>(fact.first.size()),
                  allocator);
    rapidjson::Value value;
    value.SetString(fact.second.data(),
                    static_cast<rapidjson::SizeType>(fact.second.size()), allocator);
    document.AddMember(key, value, allocator);
  }
  return "Current engine facts (JSON data):\n" + serialize(document);
}

void addString(rapidjson::Value& object, const char* key, const std::string& value,
               rapidjson::Document::AllocatorType& allocator) {
  rapidjson::Value jsonValue;
  jsonValue.SetString(value.data(), static_cast<rapidjson::SizeType>(value.size()), allocator);
  object.AddMember(rapidjson::StringRef(key), jsonValue, allocator);
}

bool addSerialized(rapidjson::Value& object, const char* key,
                   const std::string& value,
                   rapidjson::Document::AllocatorType& allocator) {
  rapidjson::Document parsed;
  parsed.Parse(value.data(), value.size());
  if (parsed.HasParseError()) {
    return false;
  }
  rapidjson::Value jsonValue;
  jsonValue.CopyFrom(parsed, allocator);
  object.AddMember(rapidjson::StringRef(key), jsonValue, allocator);
  return true;
}

const rapidjson::Value* member(const rapidjson::Value& value, const char* key) {
  if (!value.IsObject()) {
    return nullptr;
  }
  const auto found = value.FindMember(key);
  return found == value.MemberEnd() ? nullptr : &found->value;
}

std::string stringMember(const rapidjson::Value& value, const char* key) {
  const auto* v = member(value, key);
  return v && v->IsString() ? std::string(v->GetString(), v->GetStringLength()) : std::string();
}

void appendCopilotTranscript(CopilotController& copilot, const std::string& text) {
  copilot.transcript += text;
  if (copilot.transcript.size() > maxTranscript) {
    copilot.transcript.erase(0, copilot.transcript.size() - maxTranscript);
  }
  copilot.scroll = true;
}
void sendCopilotJson(CopilotController& copilot, const std::string& json) {
  if (!sendCopilotProcess(copilot.process, json)) {
    copilot.status = "Could not send to Copilot";
    appendCopilotTranscript(copilot, "\n[Could not send request to Copilot]\n");
  }
}
void findCopilotScript(CopilotController& copilot) {
    if (copilot.turnOverflow) {
      appendCopilotTranscript(copilot, "\n[Script request ignored: response exceeded the size limit]\n");
      return;
    }
    const std::string opening = "```modengine-run\n";
    const auto start = copilot.turn.find(opening);
    if (start == std::string::npos) {
      return;
    }
    const auto end = copilot.turn.find("```", start + opening.size());
    if (end == std::string::npos) {
      appendCopilotTranscript(copilot, "\n[Incomplete script request; not run]\n");
      return;
    }
    auto script = copilot.turn.substr(start + opening.size(), end - start - opening.size());
    const bool visible = std::all_of(script.begin(), script.end(), [](unsigned char ch) {
      return ch == '\n' || ch == '\t' || (ch >= 32 && ch <= 126);
    });
    if (script.empty() || script.size() > maxScript || !visible || copilot.proposedScript || copilot.turn.find(opening, end + 3) != std::string::npos) {
      appendCopilotTranscript(copilot, "\n[Script request rejected: invalid characters, size, or multiple pending requests]\n");
      return;
    }
    copilot.proposedScript = std::move(script);
}
void handleCopilotMessage(CopilotController& copilot, const std::string& line) {
    rapidjson::Document json;
    json.Parse(line.data(), line.size());
    if (json.HasParseError() || !json.IsObject()) {
      appendCopilotTranscript(copilot, "\n[Invalid Copilot protocol message]\n");
      return;
    }
    const auto* id = member(json, "id");
    const auto method = stringMember(json, "method");
    const auto* params = member(json, "params");
    if (method == "session/update" && params) {
      const auto* update = member(*params, "update");
      if (!update) {
        return;
      }
      const auto type = stringMember(*update, "sessionUpdate");
      if (type == "agent_message_chunk") {
        const auto* content = member(*update, "content");
        if (content && stringMember(*content, "type") == "text") {
          const auto text = stringMember(*content, "text");
          appendCopilotTranscript(copilot, text);
          if (copilot.turn.size() + text.size() <= maxTranscript) {
            copilot.turn += text;
          } else {
            copilot.turnOverflow = true;
          }
        }
      } else if (type == "tool_call" || type == "tool_call_update") {
        const auto call = stringMember(*update, "toolCallId");
        if (!call.empty() && copilot.toolDetails.size() < 256) {
          auto& details = copilot.toolDetails[call];
          const auto entry = serialize(*update);
          if (details.size() + entry.size() < maxScript) {
            details += entry + "\n";
          }
        }
        const auto title = stringMember(*update, "title");
        if (!title.empty()) {
          appendCopilotTranscript(copilot, "\n[Tool: " + title + "]\n");
        }
      }
      return;
    }
    if (method == "session/request_permission" && params && id) {
      CopilotPermission p;
      p.requestId = serialize(*id);
      p.description = serialize(*params);
      const auto* call = member(*params, "toolCall");
      if (call) {
        const auto details = copilot.toolDetails.find(stringMember(*call, "toolCallId"));
        if (details != copilot.toolDetails.end()) {
          p.description += "\nTool update: " + details->second;
        }
      }
      const auto* options = member(*params, "options");
      if (options && options->IsArray()) {
        for (const auto& option : options->GetArray()) {
          auto optionId = stringMember(option, "optionId");
          auto name = stringMember(option, "name");
          if (!optionId.empty() && !name.empty()) {
            p.options.emplace_back(optionId, name);
          }
        }
      }
      if (copilot.permission || p.options.empty()) {
        rapidjson::Document response(rapidjson::kObjectType);
        auto& allocator = response.GetAllocator();
        addString(response, "jsonrpc", "2.0", allocator);
        if (addSerialized(response, "id", p.requestId, allocator)) {
          rapidjson::Value outcome(rapidjson::kObjectType);
          addString(outcome, "outcome", "cancelled", allocator);
          rapidjson::Value result(rapidjson::kObjectType);
          result.AddMember("outcome", outcome, allocator);
          response.AddMember("result", result, allocator);
          sendCopilotJson(copilot, serialize(response));
        } else {
          appendCopilotTranscript(copilot, "\n[Invalid Copilot permission request ID]\n");
        }
      } else {
        copilot.permission = std::move(p);
      }
      return;
    }
    if (!method.empty() && id) {
      rapidjson::Document response(rapidjson::kObjectType);
      auto& allocator = response.GetAllocator();
      addString(response, "jsonrpc", "2.0", allocator);
      rapidjson::Value responseId;
      responseId.CopyFrom(*id, allocator);
      response.AddMember("id", responseId, allocator);
      rapidjson::Value error(rapidjson::kObjectType);
      error.AddMember("code", -32601, allocator);
      addString(error, "message", "Unsupported client method", allocator);
      response.AddMember("error", error, allocator);
      sendCopilotJson(copilot, serialize(response));
      return;
    }
    if (!id || !id->IsInt()) {
      return;
    }
    const auto* error = member(json, "error");
    if (error) {
      appendCopilotTranscript(copilot, "\n[Copilot error: " + serialize(*error) + "]\n");
      copilot.status = "Copilot error";
      if (id->GetInt() == copilot.promptId) {
        copilot.awaitingPrompt = false;
        copilot.permission.reset();
      }
      return;
    }
    const auto* result = member(json, "result");
    if (!result) {
      return;
    }
    if (id->GetInt() == 1) {
      const auto* version = member(*result, "protocolVersion");
      if (!version || !version->IsInt() || version->GetInt() != 1) {
        copilot.status = "Unsupported Copilot protocol version";
        return;
      }
      std::error_code ec;
      const auto cwd = std::filesystem::current_path(ec);
      if (ec) {
        copilot.status = "Could not determine working directory";
        return;
      }
      rapidjson::Document request(rapidjson::kObjectType);
      auto& allocator = request.GetAllocator();
      addString(request, "jsonrpc", "2.0", allocator);
      request.AddMember("id", 2, allocator);
      addString(request, "method", "session/new", allocator);
      rapidjson::Value params(rapidjson::kObjectType);
      addString(params, "cwd", cwd.string(), allocator);
      params.AddMember("mcpServers", rapidjson::Value(rapidjson::kArrayType), allocator);
      request.AddMember("params", params, allocator);
      sendCopilotJson(copilot, serialize(request));
    } else if (id->GetInt() == 2) {
      copilot.session = stringMember(*result, "sessionId");
      copilot.status = copilot.session.empty() ? "Copilot did not create a session" : "Ready";
    } else if (id->GetInt() == copilot.promptId) {
      copilot.awaitingPrompt = false;
      copilot.permission.reset();
      copilot.status = "Ready";
      appendCopilotTranscript(copilot, "\n");
      if (stringMember(*result, "stopReason") == "end_turn") {
        findCopilotScript(copilot);
      }
    }
}
}  // namespace

static void gatherFacts();

void setLLMFact(const std::string& name, const std::string& value) {
  llmFacts[name] = value;
}

bool hasCopilot() {
  posix_spawn_file_actions_t actions;
  if (posix_spawn_file_actions_init(&actions) != 0) {
    return false;
  }

  const int nullOutput = open("/dev/null", O_WRONLY | O_CLOEXEC);
  if (nullOutput < 0) {
    posix_spawn_file_actions_destroy(&actions);
    return false;
  }
  posix_spawn_file_actions_adddup2(&actions, nullOutput, STDOUT_FILENO);
  posix_spawn_file_actions_adddup2(&actions, nullOutput, STDERR_FILENO);
  posix_spawn_file_actions_addclose(&actions, nullOutput);

  char* argv[] = {const_cast<char*>("copilot"), const_cast<char*>("--version"), nullptr};
  pid_t pid = -1;
  const int result = posix_spawnp(&pid, "copilot", &actions, nullptr, argv, environ);
  posix_spawn_file_actions_destroy(&actions);
  close(nullOutput);
  if (result != 0) {
    return false;
  }

  int status = 0;
  while (waitpid(pid, &status, 0) < 0) {
    if (errno != EINTR) {
      return false;
    }
  }
  return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

namespace {

bool startCopilotProcess(CopilotProcess& process, const std::string& executable, std::string& error) {
  if (process.running) {
    error = "Copilot is already running";
    return false;
  }
  if (process.worker.joinable()) {
    process.worker.join();
  }
  {
    std::lock_guard<std::mutex> lock(process.mutex);
    process.outgoing.clear();
    process.messages.clear();
    process.queuedBytes = 0;
    process.messageBytes = 0;
  }
  int input[2] = {-1, -1}, output[2] = {-1, -1}, errors[2] = {-1, -1};
  if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, input) || pipe2(output, O_CLOEXEC) || pipe2(errors, O_CLOEXEC)) {
    error = std::strerror(errno);
    for (int fd : {input[0], input[1], output[0], output[1], errors[0], errors[1]}) {
      if (fd >= 0) {
        close(fd);
      }
    }
    return false;
  }

  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_adddup2(&actions, input[1], STDIN_FILENO);
  posix_spawn_file_actions_adddup2(&actions, output[1], STDOUT_FILENO);
  posix_spawn_file_actions_adddup2(&actions, errors[1], STDERR_FILENO);
  char* argv[] = {const_cast<char*>(executable.c_str()), const_cast<char*>("--acp"), nullptr};
  pid_t pid = -1;
  const int result = posix_spawnp(&pid, executable.c_str(), &actions, nullptr, argv, environ);
  posix_spawn_file_actions_destroy(&actions);
  close(input[1]);
  close(output[1]);
  close(errors[1]);
  if (result != 0) {
    close(input[0]);
    close(output[0]);
    close(errors[0]);
    error = std::string("could not start Copilot CLI: ") + std::strerror(result);
    return false;
  }
  nonblocking(input[0]);
  nonblocking(output[0]);
  nonblocking(errors[0]);
  process.stopping = false;
  process.running = true;
  try {
    process.worker = std::thread(copilotProcessWork, std::ref(process), input[0],
                                  output[0], errors[0], pid);
  } catch (const std::exception& exception) {
    process.running = false;
    close(input[0]);
    close(output[0]);
    close(errors[0]);
    kill(pid, SIGKILL);
    while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {}
    error = std::string("could not start Copilot I/O thread: ") + exception.what();
    return false;
  }
  error.clear();
  return true;
}

bool sendCopilotProcess(CopilotProcess& process, std::string line) {
  if (!process.running || line.find('\n') != std::string::npos ||
      line.size() > maxLineBytes) {
    return false;
  }
  line.push_back('\n');
  std::lock_guard<std::mutex> lock(process.mutex);
  if (process.queuedBytes + line.size() > maxQueuedBytes) {
    return false;
  }
  process.queuedBytes += line.size();
  process.outgoing.push_back(std::move(line));
  return true;
}

CopilotProcessRead readCopilotProcess(CopilotProcess& process) {
  std::lock_guard<std::mutex> lock(process.mutex);
  auto messages = std::move(process.messages);
  process.messages.clear();
  process.messageBytes = 0;
  return {std::move(messages), process.running};
}

void stopCopilotProcess(CopilotProcess& process) {
  process.stopping = true;
  if (process.worker.joinable()) {
    process.worker.join();
  }
}

}  // namespace

void stopCopilot(CopilotController& copilot) {
    stopCopilotProcess(copilot.process);
    copilot.started = false;
    copilot.session.clear();
    copilot.awaitingPrompt = false;
    copilot.permission.reset();
    copilot.status = "Copilot disconnected";
}
void startCopilot(CopilotController& copilot, const std::string& executable) {
    std::string error;
    if (!startCopilotProcess(copilot.process, executable, error)) {
      copilot.status = error + ". Install Copilot CLI and run copilot login.";
      return;
    }
    copilot.transcript.clear();
    copilot.session.clear();
    copilot.permission.reset();
    copilot.proposedScript.reset();
    copilot.turn.clear();
    copilot.turnOverflow = false;
    copilot.toolDetails.clear();
    copilot.nextId = 3;
    copilot.awaitingPrompt = false;
    copilot.firstPrompt = true;
    copilot.status = "Starting Copilot...";
    copilot.started = true;
    rapidjson::Document request(rapidjson::kObjectType);
    auto& allocator = request.GetAllocator();
    addString(request, "jsonrpc", "2.0", allocator);
    request.AddMember("id", 1, allocator);
    addString(request, "method", "initialize", allocator);
    rapidjson::Value params(rapidjson::kObjectType);
    params.AddMember("protocolVersion", 1, allocator);
    params.AddMember("clientCapabilities", rapidjson::Value(rapidjson::kObjectType),
                     allocator);
    rapidjson::Value clientInfo(rapidjson::kObjectType);
    addString(clientInfo, "name", "afterworld", allocator);
    addString(clientInfo, "version", "1.0", allocator);
    params.AddMember("clientInfo", clientInfo, allocator);
    request.AddMember("params", params, allocator);
    sendCopilotJson(copilot, serialize(request));
}
void cancelCopilotTurn(CopilotController& copilot) {
    if (!copilot.session.empty() && copilot.awaitingPrompt) {
      rapidjson::Document request(rapidjson::kObjectType);
      auto& allocator = request.GetAllocator();
      addString(request, "jsonrpc", "2.0", allocator);
      addString(request, "method", "session/cancel", allocator);
      rapidjson::Value params(rapidjson::kObjectType);
      addString(params, "sessionId", copilot.session, allocator);
      request.AddMember("params", params, allocator);
      sendCopilotJson(copilot, serialize(request));
    }
}

void chooseCopilotPermission(CopilotController& copilot, const std::string& option) {
    if (!copilot.permission) {
      return;
    }
    rapidjson::Document response(rapidjson::kObjectType);
    auto& allocator = response.GetAllocator();
    addString(response, "jsonrpc", "2.0", allocator);
    if (!addSerialized(response, "id", copilot.permission->requestId, allocator)) {
      appendCopilotTranscript(copilot, "\n[Invalid Copilot permission request ID]\n");
      return;
    }
    rapidjson::Value outcome(rapidjson::kObjectType);
    addString(outcome, "outcome", "selected", allocator);
    addString(outcome, "optionId", option, allocator);
    rapidjson::Value result(rapidjson::kObjectType);
    result.AddMember("outcome", outcome, allocator);
    response.AddMember("result", result, allocator);
    sendCopilotJson(copilot, serialize(response));
    copilot.permission.reset();
}

void dismissCopilotPermission(CopilotController& copilot) {
    if (!copilot.permission) {
      return;
    }
    rapidjson::Document response(rapidjson::kObjectType);
    auto& allocator = response.GetAllocator();
    addString(response, "jsonrpc", "2.0", allocator);
    if (!addSerialized(response, "id", copilot.permission->requestId, allocator)) {
      appendCopilotTranscript(copilot, "\n[Invalid Copilot permission request ID]\n");
      return;
    }
    rapidjson::Value outcome(rapidjson::kObjectType);
    addString(outcome, "outcome", "cancelled", allocator);
    rapidjson::Value result(rapidjson::kObjectType);
    result.AddMember("outcome", outcome, allocator);
    response.AddMember("result", result, allocator);
    sendCopilotJson(copilot, serialize(response));
    copilot.permission.reset();
}

bool promptCopilot(CopilotController& copilot, const std::string& prompt) {
    if (copilot.session.empty() || copilot.awaitingPrompt || copilot.permission || prompt.empty()) {
      return false;
    }
    gatherFacts();
    const bool firstPrompt = copilot.firstPrompt;
    std::string text;
    if (firstPrompt) {
      text = copilotInstructions() + "\n\n";
      copilot.firstPrompt = false;
    }
    const auto facts = formatLLMFacts();
    if (!facts.empty()) {
      text += facts + "\n\n";
    }
    if (firstPrompt) {
      text += "User: ";
    }
    text += prompt;
    appendCopilotTranscript(copilot, "\nYou: " + prompt + "\nCopilot: ");
    copilot.turn.clear();
    copilot.turnOverflow = false;
    copilot.toolDetails.clear();
    copilot.promptId = copilot.nextId++;
    copilot.awaitingPrompt = true;
    copilot.status = "Copilot is working...";
    rapidjson::Document request(rapidjson::kObjectType);
    auto& allocator = request.GetAllocator();
    addString(request, "jsonrpc", "2.0", allocator);
    request.AddMember("id", copilot.promptId, allocator);
    addString(request, "method", "session/prompt", allocator);
    rapidjson::Value params(rapidjson::kObjectType);
    addString(params, "sessionId", copilot.session, allocator);
    rapidjson::Value promptParts(rapidjson::kArrayType);
    rapidjson::Value promptText(rapidjson::kObjectType);
    addString(promptText, "type", "text", allocator);
    addString(promptText, "text", text, allocator);
    promptParts.PushBack(promptText, allocator);
    params.AddMember("prompt", promptParts, allocator);
    request.AddMember("params", params, allocator);
    sendCopilotJson(copilot, serialize(request));
    return true;
}


void updateCopilot(CopilotController& copilot) {
    const auto processRead = readCopilotProcess(copilot.process);
    for (const auto& message : processRead.messages) {
      if (message.error) {
        appendCopilotTranscript(copilot, "\n[Copilot: " + message.text + "]\n");
      } else {
        handleCopilotMessage(copilot, message.text);
      }
    }
    if (copilot.compiling.valid() &&
        copilot.compiling.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
      CopilotCompiledScript result;
      try {
        result = copilot.compiling.get();
      } catch (const std::exception& error) {
        result.error = error.what();
      }
      if (!result.binary) {
        appendCopilotTranscript(copilot, "\n[Script compile failed: " + result.error + "]\n");
      } else if (!gameapi || !gameapi->scriptRuntime) {
        appendCopilotTranscript(copilot, "\n[Script runtime is unavailable]\n");
      } else {
        try {
          const auto id = modengine::cvm::startVm(result.binary.value());
          copilot.scripts.push_back(id);
          appendCopilotTranscript(copilot, "\n[Script started; ID " + std::to_string(id) + "]\n");
        } catch (const std::exception& error) {
          appendCopilotTranscript(copilot, "\n[Script failed to start: " + std::string(error.what()) + "]\n");
        }
      }
    }
    if (copilot.started && !processRead.running) {
      copilot.started = false;
      copilot.session.clear();
      copilot.awaitingPrompt = false;
      copilot.permission.reset();
      copilot.status = "Copilot disconnected";
    }
}
void approveCopilotScript(CopilotController& copilot) {
  if (!copilot.proposedScript || copilot.compiling.valid()) {
    return;
  }
  std::string source = std::move(*copilot.proposedScript);
  copilot.proposedScript.reset();
  appendCopilotTranscript(copilot, "\n[Compiling approved script...]\n");
  try {
    copilot.compiling = std::async(std::launch::async, [source = std::move(source)] {
      CopilotCompiledScript result;
      result.binary = modengine::cvm::tinycc::compile(source, result.error);
      return result;
    });
  } catch (const std::exception& error) {
    appendCopilotTranscript(copilot, "\n[Could not start compiler: " + std::string(error.what()) + "]\n");
  }
}

void rejectCopilotScript(CopilotController& copilot) {
  copilot.proposedScript.reset();
  appendCopilotTranscript(copilot, "\n[Script rejected]\n");
}

void stopCopilotScript(CopilotController& copilot, std::uint64_t id) {
  if (!gameapi || !gameapi->scriptRuntime) {
    return;
  }
  modengine::scripting::destroy(*gameapi->scriptRuntime, id);
  copilot.scripts.erase(std::remove(copilot.scripts.begin(), copilot.scripts.end(), id), copilot.scripts.end());
}

std::optional<std::string> copilotScriptStatus(std::uint64_t id) {
  if (!gameapi || !gameapi->scriptRuntime) {
    return std::nullopt;
  }
  const auto found = gameapi->scriptRuntime->scripts.find(id);
  if (found == gameapi->scriptRuntime->scripts.end() || !found->second) {
    return std::nullopt;
  }
  const auto& vm = *found->second;
  if (vm.error) {
    return "Fault: " + *vm.error;
  }
  return vm.isHalted ? "Finished" : "Running";
}

static void gatherFacts() {
  llmFacts.clear();
  setLLMFact("game-author", "brad medeiros");

}

