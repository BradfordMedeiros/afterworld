#ifndef MOD_AFTERWORLD_DEBUG
#define MOD_AFTERWORLD_DEBUG

#include <iostream>
#include <vector>
#include "../../ModEngine/src/cscript/cscript_binding.h"
#include "./global.h"
#include "./controls.h"
#include "./spawn.h"
#include "./interaction/cutscene.h"
#include "./tags.h"
#include "./options.h"
#include "./gamecontrol/entity.h"
#include "./gameworld/progress.h"
#include "./gameworld/weather.h"
#include "./gameworld/quest.h"
#include "./ai/scene_ai.h"
#include "./resources/sound.h"
#include "../../ModEngine/src/scene/objtypes/sound/midi/midi.h"

void debugOnFrame();
void debugOnKey(int key, int scancode, int action, int mods);

// nice for debugging, but don't use permanently 
// since hard to eg save state etc 
void simpleOnFrame(std::function<void()> fn, float duration);

void onDebugMessage(std::string& key, std::any& value);

#endif 