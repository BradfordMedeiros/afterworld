#include "copilot_console.h"
#include "copilot_controller.h"

#include <imgui.h>

#include <cfloat>
#include <string>

namespace {
CopilotController copilot;

void renderCopilotController(CopilotController& copilot) {
    if (!copilot.started) {
      static bool copilotAvailable = hasCopilot();
      ImGui::BeginDisabled(!copilotAvailable);
      if (ImGui::Button("Start Copilot")) {
        startCopilot(copilot);
      }
      ImGui::EndDisabled();
      ImGui::SameLine();
      ImGui::TextUnformatted(copilotAvailable ? copilot.status.c_str() : "Copilot not installed");
    }else {
      if (ImGui::Button("Disconnect Copilot")) {
        stopCopilot(copilot);
      }
      if (copilot.awaitingPrompt) {
        ImGui::SameLine();
        if (ImGui::Button("Cancel turn")) {
          cancelCopilotTurn(copilot);
        }
      }
    }
    if (copilot.started) {
      ImGui::SameLine();
      ImGui::TextUnformatted(copilot.status.c_str());
    }
    ImGui::TextWrapped("Copilot uses your CLI login and permissions; existing rules may automatically allow tools. Compilation and VM scripts are not a security sandbox.");

    ImGui::BeginChild("CopilotOutput", ImVec2(0, 220), true);
    ImGui::TextUnformatted(copilot.transcript.c_str());
    if (copilot.scroll) {
      ImGui::SetScrollHereY(1.0f);
      copilot.scroll = false;
    }
    ImGui::EndChild();

    if (copilot.permission) {
      ImGui::TextWrapped("Copilot requests permission:");
      ImGui::BeginChild("CopilotPermission", ImVec2(0, 120), true, ImGuiWindowFlags_HorizontalScrollbar);
      ImGui::TextUnformatted(copilot.permission->description.c_str());
      ImGui::EndChild();
      for (const auto& option : copilot.permission->options) {
        ImGui::PushID(option.first.c_str());
        const bool selected = ImGui::Button(option.second.c_str());
        ImGui::PopID();
        if (selected) {
          chooseCopilotPermission(copilot, option.first);
          break;
        }
        ImGui::SameLine();
      }
      if (copilot.permission && ImGui::Button("Dismiss permission")) {
        dismissCopilotPermission(copilot);
      }
      ImGui::NewLine();
    }
    if (copilot.proposedScript) {
      ImGui::TextWrapped("Copilot requests running this C program. Review before approving:");
      ImGui::BeginChild("CopilotScript", ImVec2(0, 180), true, ImGuiWindowFlags_HorizontalScrollbar);
      ImGui::TextUnformatted(copilot.proposedScript->c_str());
      ImGui::EndChild();
      if (ImGui::Button("Approve and run")) {
        approveCopilotScript(copilot);
      }
      ImGui::SameLine();
      if (ImGui::Button("Reject script")) {
        rejectCopilotScript(copilot);
      }
    }
    for (auto it = copilot.scripts.begin(); it != copilot.scripts.end();) {
      const auto status = copilotScriptStatus(*it);
      if (!status) {
        it = copilot.scripts.erase(it);
        continue;
      }
      const auto id = *it;
      const auto label = "Stop script " + std::to_string(id);
      if (ImGui::Button(label.c_str())) {
        stopCopilotScript(copilot, id);
        it = copilot.scripts.begin();
      } else {
        ImGui::SameLine();
        ImGui::TextUnformatted(status->c_str());
        ++it;
      }
    }
    static char input[8192] = {};
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::InputText("##CopilotInput", input, sizeof(input), ImGuiInputTextFlags_EnterReturnsTrue)) {
      if (promptCopilot(copilot, input)) {
        input[0] = '\0';
      }
    }
}
struct CopilotLifetime {
  ~CopilotLifetime() {
    stopCopilot(copilot);
  }
};

CopilotLifetime lifetime;
}

void renderLLMConsole() {
  renderCopilotController(copilot);
}

void updateLLMConsole() {
  updateCopilot(copilot);
}
