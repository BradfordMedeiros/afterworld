#include <afterworld.h>

int main(void) {
  mod_optional_int owner;
  game_getScriptOwner(&owner);
  if (!owner.present) {
    modprint("autogun: no owning gun object\n");
    return 1;
  }

  mod_optional_int screen;
  game_findChildObjBySuffix(&screen, owner.value, "screen");
  if (!screen.present) {
    modprint("autogun: could not find screen submodel\n");
    return 1;
  }

  const unsigned int textureId = game_createTexture("autogun-screen", 256, 128);
  mod_attribute textureAttribute;
  mod_attr_string(&textureAttribute, "texture", "autogun-screen");
  mod_setObjectAttr(screen.value, &textureAttribute);
  const int sceneId = mod_listSceneId(owner.value);

  const char *texturePath = "../gameresources/textures/controls/up-down.png";
  game_preloadTexture(sceneId, "cvm-autogun-texture-source", texturePath);
  mod_optional_uint shader;
  mod_shaderByName(&shader, "storyboard");
  if (!shader.present) {
    game_loadShader(&shader, "storyboard", "../afterworld/shaders/storyboard");
  }
  const mod_texture_rect_options fill = {
      .texture = texturePath,
      .opacity = 1.0f,
      .tint = {0.4f, 0.4f, 1.f, 1.f},
      .shader = shader,
  };
  int counter = 42;
  int wasPressed = 0;

  while (1) {
    const int pressed = mod_isMouseButtonDown(0);
    if (pressed && !wasPressed && counter > 0) {
      --counter;
    }
    wasPressed = pressed;

    char countText[3];
    if (counter >= 10) {
      countText[0] = (char)('0' + (counter / 10));
      countText[1] = (char)('0' + (counter % 10));
      countText[2] = '\0';
    } else {
      countText[0] = (char)('0' + counter);
      countText[1] = '\0';
    }

    game_drawTextureRect(textureId, 0.0f, 0.0f, 2.0f, 2.0f, &fill);
    game_drawTextureText(textureId, countText, 256.f * 0.5f, 80.0f, 160, 0);
    mod_yield();
  }
}
