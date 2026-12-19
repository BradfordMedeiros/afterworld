#ifndef MOD_AFTERWORLD_BINDING
#define MOD_AFTERWORLD_BINDING

#include <iostream>
#include <string>
#include <vector>
#include "../../ModEngine/src/resource_validation.h"
#include <stack>
#include "./ai/scene_ai.h"
#include "./animation/scene_animation.h"
#include "./gamecontrol/entity.h"
#include "./gamecontrol/mode.h"
#include "./gameworld/daynight.h"
#include "./gameworld/surface.h"
#include "./gameworld/triggerzone.h"
#include "./gameworld/curves.h"
#include "./core/weapons/weapon.h"
#include "./core/movement/movement.h"
#include "./core/inventory.h"
#include "./core/vehicles/vehicles.h"
#include "./core/scene_core.h"
#include "./tags.h"
#include "./interaction/dialog.h"
#include "./interaction/terminal.h"
#include "./interaction/cutscene.h"
#include "./interaction/in-game-ui.h"
#include "./debug.h"
#include "./gameworld/weather.h"
#include "./resources/sound.h"
#include "./gameworld/water.h"
#include "./gameworld/audio.h"
#include "./director/spawn.h"
#include "./director/director.h"
#include "./global.h"
#include "./ui/mainui.h"
#include "./collision.h"
#include "./vector_gfx.h"
#include "./gameworld/progress.h"
#include "./gameworld/quest.h"
#include "./gameworld/achievement.h"
#include "./gameworld/presence.h"
#include "./options.h"
#include "./compile.h"
#include "./arcade/arcade.h"
#include "./scene_routing.h"
#include "./interfaces.h"
#include "./ui/imgui/editorui.h"
#include "../../ModEngine/src/cvm/riscv_vm.h"

std::vector<CScriptBinding> getUserBindings(CustomApiBindings& api);
AdditionalResourceValidation getAdditionalPathsToValidate();
void setupGameCompileFn(std::unordered_map<std::string, std::string>& args);
std::optional<GameMode> getManagedSceneGameMode();
void goToLevel(std::string levelShortName);

AdditionalVmSysCalls getAdditionalVmSysCalls();
void exportSteamConfig(std::string exportPath);

#endif