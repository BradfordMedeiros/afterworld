#ifndef AFTERWORLD_CVM_GUEST_API_H
#define AFTERWORLD_CVM_GUEST_API_H

#include "modengine.h"

typedef struct {
  int present;
  int objectId;
  float u;
  float v;
} mod_texture_hit;

typedef struct {
  const char *texture;
  float opacity;
  unsigned int reserved;
  mod_vec4 tint;
  mod_optional_uint shader;
} mod_texture_rect_options;

#define GAME_QUEST_INACTIVE 0
#define GAME_QUEST_ACTIVE 1
#define GAME_QUEST_COMPLETED 2
#define GAME_QUEST_FAILED 3

static unsigned long mod_floatBits(float value) {
  union {
    float value;
    unsigned int bits;
  } converted = { value };
  return (unsigned long)converted.bits;
}

static int game_currentGameMode(char *mod_buffer, unsigned long mod_capacity) {
  unsigned long mod_args[6] = {0};
  unsigned long mod_string_result[2] = {(unsigned long)mod_buffer, mod_capacity};
  mod_args[5] = (unsigned long)mod_string_result;
  unsigned long mod_word = mod_api_call(0x1000, mod_args);
  return (mod_word & 1) ? (int)(mod_word >> 1) : -1;
}

static int game_getDefaultPlayerIndex(void) {
  unsigned long mod_args[6] = {0};
  return (int)(unsigned int)mod_api_call(0x1001, mod_args);
}

static void game_getEntityForPlayerIndex(mod_optional_int *mod_result, int playerIndex) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)playerIndex};
  unsigned long mod_word = mod_api_call(0x1002, mod_args);
  modprint("vm: playerIndex: entity: modword %d", (int)mod_word);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void game_setTempCamera(mod_optional_int camera, int playerIndex) {
  unsigned long mod_args[6] = {
      (unsigned long)(unsigned int)camera.present,
      (unsigned long)(unsigned int)(camera.present == 1 ? camera.value : 0),
      (unsigned long)(unsigned int)playerIndex};
  (void)mod_api_call(0x1003, mod_args);
}

static int game_getEntityPositionByPlayerIndex(mod_vec3 *mod_result, int playerIndex) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)playerIndex};
  mod_args[5] = (unsigned long)mod_result;
  unsigned long mod_word = mod_api_call(0x1004, mod_args);
  return (int)(mod_word & 1);
}

static void game_applyImpulseAffectMovement(int id, const mod_vec3 *impulse) {
  unsigned long mod_args[6] = {(unsigned long)(unsigned int)id, (unsigned long)impulse};
  (void)mod_api_call(0x1005, mod_args);
}

static void game_changeGun(const char *gun) {
  unsigned long mod_args[6] = {(unsigned long)gun};
  (void)mod_api_call(0x1006, mod_args);
}

// Writes newline-separated level names and returns the required buffer length, or -1.
static int game_allLevelNames(char *mod_buffer, unsigned long mod_capacity) {
  unsigned long mod_args[6] = {0};
  unsigned long mod_string_result[2] = {(unsigned long)mod_buffer, mod_capacity};
  mod_args[5] = (unsigned long)mod_string_result;
  unsigned long mod_word = mod_api_call(0x1007, mod_args);
  return (mod_word & 1) ? (int)(mod_word >> 1) : -1;
}

static void game_goToLevel(const char *levelShortName) {
  unsigned long mod_args[6] = {(unsigned long)levelShortName};
  (void)mod_api_call(0x1008, mod_args);
}

static void game_getLookAtId(mod_optional_int *mod_result) {
  unsigned long mod_args[6] = {0};
  unsigned long mod_word = mod_api_call(0x1009, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void game_getScriptOwner(mod_optional_int *mod_result) {
  unsigned long mod_args[6] = {0};
  unsigned long mod_word = mod_api_call(0x100b, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

// position may be null for non-positional audio.
static void game_playMixedSound(const char *name, const mod_vec3 *position) {
  unsigned long mod_args[6] = {(unsigned long)name, (unsigned long)position};
  (void)mod_api_call(0x100a, mod_args);
}

static unsigned int game_createTexture(const char *name, unsigned int width,
                                       unsigned int height) {
  unsigned long mod_args[6] = {
      (unsigned long)name,
      (unsigned long)width,
      (unsigned long)height,
  };
  return (unsigned int)mod_api_call(0x100c, mod_args);
}

static void game_drawTextureRect(unsigned int textureId, float centerX,
                                 float centerY, float width, float height,
                                 const mod_texture_rect_options *options) {
  unsigned long mod_args[6] = {
      (unsigned long)textureId,
      mod_floatBits(centerX),
      mod_floatBits(centerY),
      mod_floatBits(width),
      mod_floatBits(height),
      (unsigned long)options,
  };
  (void)mod_api_call(0x100d, mod_args);
}

static void game_drawTextureText(unsigned int textureId, const char *text,
                                  float left, float top, unsigned int font_size,
                                  const mod_vec4 *tint) {
  unsigned long mod_args[6] = {
      (unsigned long)text,
      (unsigned long)textureId,
      mod_floatBits(left),
      mod_floatBits(top),
      (unsigned long)font_size,
      (unsigned long)tint,
  };
  (void)mod_api_call(0x1010, mod_args);
}

static void game_findChildObjBySuffix(mod_optional_int *mod_result,
                                      int object_id, const char *suffix) {
  unsigned long mod_args[6] = {
      (unsigned long)(unsigned int)object_id,
      (unsigned long)suffix,
  };
  unsigned long mod_word = mod_api_call(0x1011, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (int)(unsigned int)(mod_word >> 1);
}

static void game_loadShader(mod_optional_uint *mod_result, const char *name,
                            const char *directory) {
  unsigned long mod_args[6] = {
      (unsigned long)name,
      (unsigned long)directory,
  };
  unsigned long mod_word = mod_api_call(0x1012, mod_args);
  mod_result->present = (int)(mod_word & 1);
  mod_result->value = (unsigned int)(mod_word >> 1);
}

static void game_getLookAtTextureHit(mod_texture_hit *result) {
  unsigned long mod_args[6] = {(unsigned long)result};
  (void)mod_api_call(0x100e, mod_args);
}

// owner.present = 0 and a null name create a standalone unnamed inventory.
static void game_createInventory(mod_optional_int *result, mod_optional_int owner,
                                 const char *name) {
  unsigned long args[6] = {
      (unsigned long)(unsigned int)owner.present,
      (unsigned long)(unsigned int)(owner.present == 1 ? owner.value : 0),
      (unsigned long)name,
  };
  unsigned long word = mod_api_call(0x1013, args);
  result->present = (int)(word & 1);
  result->value = (int)(unsigned int)(word >> 1);
}

static int game_removeInventory(int inventory) {
  unsigned long args[6] = {(unsigned long)(unsigned int)inventory};
  return (int)mod_api_call(0x1014, args);
}

static void game_getInventoryByName(mod_optional_int *result, const char *name) {
  unsigned long args[6] = {(unsigned long)name};
  unsigned long word = mod_api_call(0x1015, args);
  result->present = (int)(word & 1);
  result->value = (int)(unsigned int)(word >> 1);
}

static void game_getInventoryByEntity(mod_optional_int *result, int entity) {
  unsigned long args[6] = {(unsigned long)(unsigned int)entity};
  unsigned long word = mod_api_call(0x1016, args);
  result->present = (int)(word & 1);
  result->value = (int)(unsigned int)(word >> 1);
}

static void game_getInventoryItemCount(mod_optional_int *result, int inventory,
                                       const char *item) {
  unsigned long args[6] = {(unsigned long)(unsigned int)inventory,
                           (unsigned long)item};
  unsigned long word = mod_api_call(0x1017, args);
  result->present = (int)(word & 1);
  result->value = (int)(unsigned int)(word >> 1);
}

static int game_setInventoryItemCount(int inventory, const char *item, int count) {
  unsigned long args[6] = {(unsigned long)(unsigned int)inventory,
                           (unsigned long)item,
                           (unsigned long)(unsigned int)count};
  return (int)mod_api_call(0x1018, args);
}

static int game_setQuestStatus(const char *name, int status) {
  unsigned long args[6] = {
      (unsigned long)name,
      (unsigned long)(unsigned int)status,
  };
  return (int)mod_api_call(0x1019, args);
}

////////// Extra convenience utilties
// Eg not calling through the ABI
static void game_preloadTexture(int sceneId, const char *objectName, const char *textureName) {
  mod_vec3 position = {10000.0f, -10000.0f, 10000.0f};
  mod_attribute attributes[2];
  mod_attr_string(&attributes[0], "texture", textureName);
  mod_attr_vec3(&attributes[1], "position", &position);

  mod_optional_int placeholder;
  mod_makeObject(&placeholder, sceneId, objectName, attributes, 2);
}

float gameutil_sqrtf(float x){
    if (x <= 0.0f){
        return 0.0f;
    }
    float guess = x > 1.0f ? x : 1.0f;
    for (int i = 0; i < 10; i++){
        guess = (guess + x / guess) * 0.5f;
    }
    return guess;
}


#endif