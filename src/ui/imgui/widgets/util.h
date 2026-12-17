#pragma once

#include "../../../../../ModEngine/src/ui/gui.h"
#include "../../../../src/ai/ai.h"
#include "../../../../src/gamecontrol/gametypes.h"
#include "../../../../src/gamecontrol/entity.h"
#include "../../../../src/ui/mainui.h"
#include "../../../scene_routing.h"
#include "./console_core.h"
#include "../common.h"

void renderConsole(bool includePanel);

// This is a bit different not a widget, but this just sponors the drawing of the text
void onAlertFrame(bool showAlerts);
void pushAlertMessage(std::string message);


void renderAnimations(bool includePanel);
void renderGameType(bool includePanel);
void renderHitpoints(bool includePanel);
void renderInventory(bool includePanel);
void renderAchievementsPanel(bool includePanel);
void renderRichPresencePanel(bool includePanel);

void drawInputVisualization();


///
struct LetterboxFade {
  std::string title;
  std::optional<float> animationDuration;
  std::optional<float> animationHold;
  std::optional<float> fadeOutDuration;
  glm::vec4 boxColor;
  std::optional<glm::vec4> fadeColor;
  float fontSize;
};
void showLetterBox(std::string title, float duration);
void showLetterBoxHold(std::string title, float fadeInTime);
void hideLetterBox();

void drawFade();

void renderTerminal(bool includePanel);
void renderNavigation(bool includePanel, std::function<void()> fn);
void renderLevelPanel(bool includePanel);
void renderTriggerPanel(bool includePanel);