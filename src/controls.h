#ifndef MOD_AFTERWORLD_CONTROLS
#define MOD_AFTERWORLD_CONTROLS

#include "./util.h"
#include "./core/weapons/weapon.h"
#include "./global.h"

bool isJumpKey(int key);
bool isGrindKey(int key);
bool isReverseGrindKey(int key);
bool isMoveForwardKey(int key);
bool isMoveBackwardKey(int key);
bool isMoveLeftKey(int key);
bool isMoveRightKey(int key);
bool isCrouchKey(int key);
bool isClimbKey(int key);
bool isInteractKey(int key);
bool isPauseKey(int key);

bool isFireButton(int button);
bool isAimButton(int button);
bool isModifierButton(int button);
bool isTeleportButton(int button);
bool isExitTerminalKey(int button);
bool isToggleThirdPersonKey(int button);
bool isReloadKey(int button);

void handleHotkey(int key, int action);
void maybeChangeGunUpdateUi(const char* gun);

//////////////////////
struct RemappedKey {
  int playerPort;
  int key;
  int scancode;
  int action;
  int mods;
};
RemappedKey remapDeviceKeys(int key, int scancode, int action, int mods);
std::vector<RemappedKey> remapFrameToKeys(int joystick, ControlInfo2& controls);

struct RemappedMouseMovement {
  int playerPort;
  double xPos; 
  double yPos;
  float xNdc;
  float yNdc;
};
std::optional<RemappedKey> remapControllerToKeys(int joystick, BUTTON_TYPE button, bool keyDown);



RemappedMouseMovement remapMouseMovement(double xPos, double yPos, float xNdc, float yNdc);

struct RemappedMouseCallback {
  int playerPort;
  int button;
  int action;
  int mods;
};

RemappedMouseCallback remapMouseCallback(int button, int action, int mods);
std::vector<RemappedMouseCallback> remapFrameToMouse(int joystick, ControlInfo2& controls);

struct RemappedScrollCallback {
  int playerPort;
  double amount;
};
RemappedScrollCallback remapScrollCallback(double amount);


bool leftMouseDown();
bool rightMouseDown();
bool middleMouseDown();
glm::vec2 getMouseVelocity();

struct ControlBinding {
  std::string text;
  int* currentKey;
};
std::vector<ControlBinding> controlBindings();

void initControls();
glm::vec2 getMouseSensitivty();
void updateMouseSensitivity(float x, float y);

#endif