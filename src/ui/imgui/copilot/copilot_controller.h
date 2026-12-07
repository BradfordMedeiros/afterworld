#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <future>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

struct CopilotProcess {
  struct Message {
    bool error;
    std::string text;
  };

  std::atomic<bool> running{false};
  std::atomic<bool> stopping{false};
  std::mutex mutex;
  std::deque<std::string> outgoing;
  std::deque<Message> messages;
  std::size_t queuedBytes = 0;
  std::size_t messageBytes = 0;
  std::thread worker;
};

struct CopilotPermission {
  std::string requestId;
  std::string description;
  std::vector<std::pair<std::string, std::string>> options;
};

struct CopilotCompiledScript {
  std::optional<std::string> binary;
  std::string error;
};

struct CopilotController {
  CopilotProcess process;
  std::string status = "Copilot not started";
  std::string session;
  std::string transcript;
  std::string turn;
  std::map<std::string, std::string> toolDetails;
  std::optional<CopilotPermission> permission;
  std::optional<std::string> proposedScript;
  std::future<CopilotCompiledScript> compiling;
  std::vector<std::uint64_t> scripts;
  int nextId = 3;
  int promptId = 0;
  bool awaitingPrompt = false;
  bool firstPrompt = true;
  bool scroll = false;
  bool started = false;
  bool turnOverflow = false;
};

void setLLMFact(const std::string& name, const std::string& value);
bool hasCopilot();
void startCopilot(CopilotController& copilot, const std::string& executable = "copilot");
void stopCopilot(CopilotController& copilot);
bool promptCopilot(CopilotController& copilot, const std::string& prompt);
void cancelCopilotTurn(CopilotController& copilot);
void chooseCopilotPermission(CopilotController& copilot, const std::string& option);
void dismissCopilotPermission(CopilotController& copilot);
void approveCopilotScript(CopilotController& copilot);
void rejectCopilotScript(CopilotController& copilot);
void updateCopilot(CopilotController& copilot);
void stopCopilotScript(CopilotController& copilot, std::uint64_t id);
std::optional<std::string> copilotScriptStatus(std::uint64_t id);
