#include "copilot_process.h"

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace {
constexpr std::size_t maxQueuedBytes = 2 * 1024 * 1024;
constexpr std::size_t maxLineBytes = 1024 * 1024;

void nonblocking(int fd) {
  const int flags = fcntl(fd, F_GETFL);
  if (flags != -1) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}
}

CopilotProcess::~CopilotProcess() { stop(); }

bool CopilotProcess::start(const std::string& executable, std::string& error) {
  if (running_) {
    error = "Copilot is already running";
    return false;
  }
  if (worker_.joinable()) worker_.join();
  {
    std::lock_guard<std::mutex> lock(mutex_);
    outgoing_.clear();
    messages_.clear();
    queuedBytes_ = 0;
    messageBytes_ = 0;
  }
  int input[2] = {-1, -1}, output[2] = {-1, -1}, errors[2] = {-1, -1};
  if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, input) ||
      pipe2(output, O_CLOEXEC) || pipe2(errors, O_CLOEXEC)) {
    error = std::strerror(errno);
    for (int fd : {input[0], input[1], output[0], output[1], errors[0], errors[1]})
      if (fd >= 0) close(fd);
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
  stopping_ = false;
  running_ = true;
  try {
    worker_ = std::thread(&CopilotProcess::work, this, input[0], output[0], errors[0], pid);
  } catch (const std::exception& exception) {
    running_ = false;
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

bool CopilotProcess::send(std::string line) {
  if (!running_ || line.find('\n') != std::string::npos || line.size() > maxLineBytes)
    return false;
  line.push_back('\n');
  std::lock_guard<std::mutex> lock(mutex_);
  if (queuedBytes_ + line.size() > maxQueuedBytes) return false;
  queuedBytes_ += line.size();
  outgoing_.push_back(std::move(line));
  return true;
}

std::deque<CopilotProcess::Message> CopilotProcess::takeMessages() {
  std::lock_guard<std::mutex> lock(mutex_);
  auto messages = std::move(messages_);
  messages_.clear();
  messageBytes_ = 0;
  return messages;
}

bool CopilotProcess::running() const { return running_; }

void CopilotProcess::stop() {
  stopping_ = true;
  if (worker_.joinable()) worker_.join();
}

void CopilotProcess::post(bool error, std::string text) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (messageBytes_ + text.size() > maxQueuedBytes || messages_.size() >= 8192) {
    stopping_ = true;
    if (messages_.empty() || messages_.back().text != "Copilot output limit exceeded")
      messages_.push_back({true, "Copilot output limit exceeded"});
    return;
  }
  messageBytes_ += text.size();
  messages_.push_back({error, std::move(text)});
}

void CopilotProcess::work(int input, int output, int errors, int pid) {
  std::string outBuffer, errBuffer, pending;
  std::size_t sent = 0;
  bool outputOpen = true, errorsOpen = true;
  int status = 0;
  bool exited = false;
  std::chrono::steady_clock::time_point drainUntil;
  while (!stopping_) {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      if (pending.empty() && !outgoing_.empty()) {
        pending = std::move(outgoing_.front());
        outgoing_.pop_front();
        queuedBytes_ -= pending.size();
        sent = 0;
      }
    }
    pollfd fds[] = {{exited ? -1 : input, static_cast<short>(pending.empty() ? 0 : POLLOUT), 0},
                    {outputOpen ? output : -1, POLLIN, 0},
                    {errorsOpen ? errors : -1, POLLIN, 0}};
    if (poll(fds, 3, 100) < 0 && errno != EINTR) {
      post(true, std::string("Copilot I/O failed: ") + std::strerror(errno));
      break;
    }
    if (fds[0].revents & POLLOUT) {
      const auto count = ::send(input, pending.data() + sent, pending.size() - sent, MSG_NOSIGNAL);
      if (count > 0) {
        sent += static_cast<std::size_t>(count);
        if (sent == pending.size()) pending.clear();
      } else if (count < 0 && errno != EINTR && errno != EAGAIN) {
        post(true, "Copilot input closed");
        break;
      }
    }
    if (!pending.empty() && (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL))) {
      post(true, "Copilot input closed");
      break;
    }
    for (int index = 1; index <= 2; ++index) {
      if (!(fds[index].revents & (POLLIN | POLLHUP | POLLERR))) continue;
      auto& buffer = index == 1 ? outBuffer : errBuffer;
      char bytes[4096];
      const auto count = read(fds[index].fd, bytes, sizeof(bytes));
      if (count > 0) {
        buffer.append(bytes, static_cast<std::size_t>(count));
        if (buffer.size() > maxLineBytes) {
          post(true, "Copilot message exceeds the size limit");
          stopping_ = true;
          break;
        }
        std::size_t newline;
        while ((newline = buffer.find('\n')) != std::string::npos) {
          post(index == 2, buffer.substr(0, newline));
          buffer.erase(0, newline + 1);
        }
      } else if (count == 0) {
        if (!buffer.empty()) post(index == 2, std::move(buffer));
        if (index == 1) outputOpen = false;
        else errorsOpen = false;
      } else if (errno != EINTR && errno != EAGAIN) {
        post(true, std::string("Copilot output read failed: ") + std::strerror(errno));
        stopping_ = true;
        break;
      }
    }
    if (!exited) {
      const auto waited = waitpid(pid, &status, WNOHANG);
      if (waited == pid || (waited < 0 && errno == ECHILD)) {
        exited = true;
        drainUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
      } else if (waited < 0 && errno != EINTR) {
        post(true, std::string("Could not wait for Copilot: ") + std::strerror(errno));
        break;
      }
    }
    if (exited && ((!outputOpen && !errorsOpen) ||
                   std::chrono::steady_clock::now() >= drainUntil)) break;
  }
  close(input);
  close(output);
  close(errors);
  if (!exited) {
    kill(pid, SIGTERM);
    for (int i = 0; i < 20; ++i) {
      const auto waited = waitpid(pid, &status, WNOHANG);
      if (waited == pid || (waited < 0 && errno == ECHILD)) { exited = true; break; }
      std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
    if (!exited) {
      kill(pid, SIGKILL);
      while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
    }
  }
  if (!stopping_) post(true, "Copilot CLI exited");
  running_ = false;
}
