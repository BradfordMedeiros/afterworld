#pragma once

#include <atomic>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

class CopilotProcess {
public:
  struct Message {
    bool error;
    std::string text;
  };

  CopilotProcess() = default;
  ~CopilotProcess();
  CopilotProcess(const CopilotProcess&) = delete;
  CopilotProcess& operator=(const CopilotProcess&) = delete;

  bool start(const std::string& executable, std::string& error);
  bool send(std::string line);
  std::deque<Message> takeMessages();
  bool running() const;
  void stop();

private:
  void work(int input, int output, int errors, int pid);
  void post(bool error, std::string text);

  std::atomic<bool> running_{false};
  std::atomic<bool> stopping_{false};
  std::mutex mutex_;
  std::deque<std::string> outgoing_;
  std::deque<Message> messages_;
  std::size_t queuedBytes_ = 0;
  std::size_t messageBytes_ = 0;
  std::thread worker_;
};
