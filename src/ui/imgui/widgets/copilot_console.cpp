#include "copilot_console.h"
#include "copilot_process.h"

#include "../../../../../ModEngine/src/cscript/cscript_binding.h"
#include "../../../../../ModEngine/src/cvm/engine_api_bindings.h"
#include "../../../../../ModEngine/src/cvm/tinycc_compiler.h"
#include "../../../../../ModEngine/src/cvm/scripting/script_runtime.h"

#include <imgui.h>
#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <filesystem>
#include <future>
#include <iostream>
#include <map>
#include <optional>
#include <string>
#include <vector>

extern CustomApiBindings* gameapi;

namespace {
constexpr std::size_t maxTranscript = 256 * 1024;
constexpr std::size_t maxScript = 64 * 1024;
const char instructions[] =
    "You are chatting through an in-game console. To request running a new "
    "freestanding C script in the ModEngine VM, put exactly one complete C "
    "program in a fenced block tagged modengine-run. The player must approve "
    "it; do not claim it ran until the player reports the result. Programs "
    "include <modengine.h>, define int main(void), and should call mod_yield() "
    "between frames. Engine bindings are a restricted subset of CScript. "
    "For object creation and typed attributes, see tools/cvm/include/modengine.h "
    "and docs/scripting-vm.md in the ModEngine working directory.";

std::string quote(const std::string& value) {
  rapidjson::StringBuffer buffer;
  rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
  writer.String(value.data(), static_cast<rapidjson::SizeType>(value.size()));
  return std::string(buffer.GetString(), buffer.GetSize());
}

std::string serialize(const rapidjson::Value& value) {
  rapidjson::StringBuffer buffer;
  rapidjson::Writer<rapidjson::StringBuffer> writer(buffer);
  value.Accept(writer);
  return std::string(buffer.GetString(), buffer.GetSize());
}

const rapidjson::Value* member(const rapidjson::Value& value, const char* key) {
  if (!value.IsObject()) return nullptr;
  const auto found = value.FindMember(key);
  return found == value.MemberEnd() ? nullptr : &found->value;
}

std::string stringMember(const rapidjson::Value& value, const char* key) {
  const auto* v = member(value, key);
  return v && v->IsString() ? std::string(v->GetString(), v->GetStringLength()) : std::string();
}

struct Permission {
  std::string requestId;
  std::string description;
  std::vector<std::pair<std::string, std::string>> options;
};

struct CompiledScript {
  std::optional<std::string> binary;
  std::string error;
};

class Console {
  friend struct CopilotConsoleTest;
public:
  void start(const std::string& executable = "copilot") {
    std::string error;
    if (!process_.start(executable, error)) {
      status_ = error + ". Install Copilot CLI and run copilot login.";
      return;
    }
    transcript_.clear();
    session_.clear();
    permission_.reset();
    proposedScript_.reset();
    turn_.clear();
    turnOverflow_ = false;
    toolDetails_.clear();
    nextId_ = 3;
    awaitingPrompt_ = false;
    firstPrompt_ = true;
    status_ = "Starting Copilot...";
    started_ = true;
    send("{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\","
         "\"params\":{\"protocolVersion\":1,\"clientCapabilities\":{},"
         "\"clientInfo\":{\"name\":\"afterworld\",\"version\":\"1.0\"}}}");
  }

  void stop() {
    process_.stop();
    started_ = false;
    session_.clear();
    awaitingPrompt_ = false;
    permission_.reset();
    status_ = "Copilot disconnected";
  }

  void prompt(const std::string& prompt) {
    if (session_.empty() || awaitingPrompt_ || permission_ || prompt.empty()) return;
    std::string text = prompt;
    if (firstPrompt_) {
      text = std::string(instructions) + "\n\nUser: " + prompt;
      firstPrompt_ = false;
    }
    append("\nYou: " + prompt + "\nCopilot: ");
    turn_.clear();
    turnOverflow_ = false;
    toolDetails_.clear();
    promptId_ = nextId_++;
    awaitingPrompt_ = true;
    status_ = "Copilot is working...";
    send("{\"jsonrpc\":\"2.0\",\"id\":" + std::to_string(promptId_) +
         ",\"method\":\"session/prompt\",\"params\":{\"sessionId\":" +
         quote(session_) + ",\"prompt\":[{\"type\":\"text\",\"text\":" +
         quote(text) + "}]}}");
  }

  void cancel() {
    if (!session_.empty() && awaitingPrompt_)
      send("{\"jsonrpc\":\"2.0\",\"method\":\"session/cancel\",\"params\":{\"sessionId\":" +
           quote(session_) + "}}");
  }

  void choosePermission(const std::string& option) {
    if (!permission_) return;
    send("{\"jsonrpc\":\"2.0\",\"id\":" + permission_->requestId +
         ",\"result\":{\"outcome\":{\"outcome\":\"selected\",\"optionId\":" +
         quote(option) + "}}}");
    permission_.reset();
  }

  void cancelPermission() {
    if (!permission_) return;
    send("{\"jsonrpc\":\"2.0\",\"id\":" + permission_->requestId +
         ",\"result\":{\"outcome\":{\"outcome\":\"cancelled\"}}}");
    permission_.reset();
  }

  void approveScript() {
    if (!proposedScript_ || compiling_.valid()) return;
    std::string source = std::move(*proposedScript_);
    proposedScript_.reset();
    append("\n[Compiling approved script...]\n");
    try {
      compiling_ = std::async(std::launch::async, [source = std::move(source)] {
        CompiledScript result;
        result.binary = modengine::cvm::tinycc::compile(source, result.error);
        return result;
      });
    } catch (const std::exception& error) {
      append("\n[Could not start compiler: " + std::string(error.what()) + "]\n");
    }
  }

  void rejectScript() { proposedScript_.reset(); append("\n[Script rejected]\n"); }

  void update() {
    for (const auto& message : process_.takeMessages()) {
      if (message.error) {
        append("\n[Copilot: " + message.text + "]\n");
      } else {
        handle(message.text);
      }
    }
    if (compiling_.valid() &&
        compiling_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
      CompiledScript result;
      try {
        result = compiling_.get();
      } catch (const std::exception& error) {
        result.error = error.what();
      }
      if (!result.binary) {
        append("\n[Script compile failed: " + result.error + "]\n");
      } else if (!gameapi || !gameapi->scriptRuntime) {
        append("\n[Script runtime is unavailable]\n");
      } else {
        try {
          modengine::scripting::VmLimits limits;
          limits.memoryBytes = 128 * 1024;
          auto vm = std::make_shared<modengine::cvm::RiscvVm>(
              std::move(*result.binary), std::cout, limits);
          modengine::cvm::bindEngineApi(*vm, *gameapi);
          const auto id = gameapi->scriptRuntime->create(vm);
          scripts_.push_back(id);
          append("\n[Script started; ID " + std::to_string(id) + "]\n");
        } catch (const std::exception& error) {
          append("\n[Script failed to start: " + std::string(error.what()) + "]\n");
        }
      }
    }
    if (started_ && !process_.running()) {
      started_ = false;
      session_.clear();
      awaitingPrompt_ = false;
      permission_.reset();
      status_ = "Copilot disconnected";
    }
  }

  void render() {
    if (!process_.running()) {
      if (ImGui::Button("Start Copilot")) start();
    } else {
      if (ImGui::Button("Disconnect Copilot")) stop();
      if (awaitingPrompt_) {
        ImGui::SameLine();
        if (ImGui::Button("Cancel turn")) cancel();
      }
    }
    ImGui::SameLine();
    ImGui::TextUnformatted(status_.c_str());
    ImGui::TextWrapped("Copilot uses your CLI login and permissions; existing rules may automatically allow tools. Compilation and VM scripts are not a security sandbox.");

    ImGui::BeginChild("CopilotOutput", ImVec2(0, 220), true);
    ImGui::TextUnformatted(transcript_.c_str());
    if (scroll_) { ImGui::SetScrollHereY(1.0f); scroll_ = false; }
    ImGui::EndChild();

    if (permission_) {
      ImGui::TextWrapped("Copilot requests permission:");
      ImGui::BeginChild("CopilotPermission", ImVec2(0, 120), true, ImGuiWindowFlags_HorizontalScrollbar);
      ImGui::TextUnformatted(permission_->description.c_str());
      ImGui::EndChild();
      for (const auto& option : permission_->options) {
        ImGui::PushID(option.first.c_str());
        const bool selected = ImGui::Button(option.second.c_str());
        ImGui::PopID();
        if (selected) { choosePermission(option.first); break; }
        ImGui::SameLine();
      }
      if (permission_ && ImGui::Button("Dismiss permission")) cancelPermission();
      ImGui::NewLine();
    }
    if (proposedScript_) {
      ImGui::TextWrapped("Copilot requests running this C program. Review before approving:");
      ImGui::BeginChild("CopilotScript", ImVec2(0, 180), true, ImGuiWindowFlags_HorizontalScrollbar);
      ImGui::TextUnformatted(proposedScript_->c_str());
      ImGui::EndChild();
      if (ImGui::Button("Approve and run")) approveScript();
      ImGui::SameLine();
      if (ImGui::Button("Reject script")) rejectScript();
    }
    if (!scripts_.empty() && gameapi && gameapi->scriptRuntime) {
      for (auto it = scripts_.begin(); it != scripts_.end();) {
        auto* vm = gameapi->scriptRuntime->get(*it);
        if (!vm) { it = scripts_.erase(it); continue; }
        const auto label = "Stop script " + std::to_string(*it);
        if (ImGui::Button(label.c_str())) {
          gameapi->scriptRuntime->destroy(*it);
          it = scripts_.erase(it);
        } else {
          ImGui::SameLine();
          if (vm->faulted()) ImGui::Text("Fault: %s", vm->fault()->c_str());
          else if (vm->halted()) ImGui::TextUnformatted("Finished");
          else ImGui::TextUnformatted("Running");
          ++it;
        }
      }
    }
    static char input[8192] = {};
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputText("##CopilotInput", input, sizeof(input), ImGuiInputTextFlags_EnterReturnsTrue)) {
      if (!session_.empty() && !awaitingPrompt_ && !permission_) {
        prompt(input);
        input[0] = '\0';
      }
    }
  }

private:
  void append(const std::string& text) {
    transcript_ += text;
    if (transcript_.size() > maxTranscript)
      transcript_.erase(0, transcript_.size() - maxTranscript);
    scroll_ = true;
  }

  void send(const std::string& json) {
    if (!process_.send(json)) {
      status_ = "Could not send to Copilot";
      append("\n[Could not send request to Copilot]\n");
    }
  }

  void findScript() {
    if (turnOverflow_) {
      append("\n[Script request ignored: response exceeded the size limit]\n");
      return;
    }
    const std::string opening = "```modengine-run\n";
    const auto start = turn_.find(opening);
    if (start == std::string::npos) return;
    const auto end = turn_.find("```", start + opening.size());
    if (end == std::string::npos) {
      append("\n[Incomplete script request; not run]\n");
      return;
    }
    auto script = turn_.substr(start + opening.size(), end - start - opening.size());
    const bool visible = std::all_of(script.begin(), script.end(), [](unsigned char ch) {
      return ch == '\n' || ch == '\t' || (ch >= 32 && ch <= 126);
    });
    if (script.empty() || script.size() > maxScript || !visible ||
        proposedScript_ || turn_.find(opening, end + 3) != std::string::npos) {
      append("\n[Script request rejected: invalid characters, size, or multiple pending requests]\n");
      return;
    }
    proposedScript_ = std::move(script);
  }

  void handle(const std::string& line) {
    rapidjson::Document json;
    json.Parse(line.data(), line.size());
    if (json.HasParseError() || !json.IsObject()) {
      append("\n[Invalid Copilot protocol message]\n");
      return;
    }
    const auto* id = member(json, "id");
    const auto method = stringMember(json, "method");
    const auto* params = member(json, "params");
    if (method == "session/update" && params) {
      const auto* update = member(*params, "update");
      if (!update) return;
      const auto type = stringMember(*update, "sessionUpdate");
      if (type == "agent_message_chunk") {
        const auto* content = member(*update, "content");
        if (content && stringMember(*content, "type") == "text") {
          const auto text = stringMember(*content, "text");
          append(text);
          if (turn_.size() + text.size() <= maxTranscript) turn_ += text;
          else turnOverflow_ = true;
        }
      } else if (type == "tool_call" || type == "tool_call_update") {
        const auto call = stringMember(*update, "toolCallId");
        if (!call.empty() && toolDetails_.size() < 256) {
          auto& details = toolDetails_[call];
          const auto entry = serialize(*update);
          if (details.size() + entry.size() < maxScript) details += entry + "\n";
        }
        const auto title = stringMember(*update, "title");
        if (!title.empty()) append("\n[Tool: " + title + "]\n");
      }
      return;
    }
    if (method == "session/request_permission" && params && id) {
      Permission p;
      p.requestId = serialize(*id);
      p.description = serialize(*params);
      const auto* call = member(*params, "toolCall");
      if (call) {
        const auto details = toolDetails_.find(stringMember(*call, "toolCallId"));
        if (details != toolDetails_.end()) p.description += "\nTool update: " + details->second;
      }
      const auto* options = member(*params, "options");
      if (options && options->IsArray()) {
        for (const auto& option : options->GetArray()) {
          auto optionId = stringMember(option, "optionId");
          auto name = stringMember(option, "name");
          if (!optionId.empty() && !name.empty()) p.options.emplace_back(optionId, name);
        }
      }
      if (permission_ || p.options.empty()) {
        send("{\"jsonrpc\":\"2.0\",\"id\":" + p.requestId +
             ",\"result\":{\"outcome\":{\"outcome\":\"cancelled\"}}}");
      } else permission_ = std::move(p);
      return;
    }
    if (!method.empty() && id) {
      send("{\"jsonrpc\":\"2.0\",\"id\":" + serialize(*id) +
           ",\"error\":{\"code\":-32601,\"message\":\"Unsupported client method\"}}");
      return;
    }
    if (!id || !id->IsInt()) return;
    const auto* error = member(json, "error");
    if (error) {
      append("\n[Copilot error: " + serialize(*error) + "]\n");
      status_ = "Copilot error";
      if (id->GetInt() == promptId_) {
        awaitingPrompt_ = false;
        permission_.reset();
      }
      return;
    }
    const auto* result = member(json, "result");
    if (!result) return;
    if (id->GetInt() == 1) {
      const auto* version = member(*result, "protocolVersion");
      if (!version || !version->IsInt() || version->GetInt() != 1) {
        status_ = "Unsupported Copilot protocol version";
        return;
      }
      std::error_code ec;
      const auto cwd = std::filesystem::current_path(ec);
      if (ec) { status_ = "Could not determine working directory"; return; }
      send("{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"session/new\",\"params\":{\"cwd\":" +
           quote(cwd.string()) + ",\"mcpServers\":[]}}");
    } else if (id->GetInt() == 2) {
      session_ = stringMember(*result, "sessionId");
      status_ = session_.empty() ? "Copilot did not create a session" : "Ready";
    } else if (id->GetInt() == promptId_) {
      awaitingPrompt_ = false;
      permission_.reset();
      status_ = "Ready";
      append("\n");
      if (stringMember(*result, "stopReason") == "end_turn") findScript();
    }
  }

  CopilotProcess process_;
  std::string status_ = "Copilot not started";
  std::string session_, transcript_, turn_;
  std::map<std::string, std::string> toolDetails_;
  std::optional<Permission> permission_;
  std::optional<std::string> proposedScript_;
  std::future<CompiledScript> compiling_;
  std::vector<modengine::scripting::ScriptId> scripts_;
  int nextId_ = 3;
  int promptId_ = 0;
  bool awaitingPrompt_ = false, firstPrompt_ = true, scroll_ = false, started_ = false;
  bool turnOverflow_ = false;
};

Console& console() {
  static Console instance;
  return instance;
}
}

void renderCopilotConsole() {
  console().render();
}

void updateCopilotConsole() {
  console().update();
}
