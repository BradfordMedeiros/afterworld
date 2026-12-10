#include <afterworld.h>

static const char *whiteTexture = "./res/textures/white.png";
static const char *gridTexture = "./res/textures/blacktop.jpg";

static void drawRect(unsigned int target, float x, float y, float width,
                     float height, const char *texture) {
  game_drawTextureRect(target, x, y, width, height, texture);
}

static void drawWhiteboard(unsigned int target) {
  drawRect(target, 0.0f, 0.0f, 2.0f, 2.0f, whiteTexture);

  const float border[] = {-0.85f, 0.85f};
  for (int i = 0; i < 2; ++i) {
    drawRect(target, 0.0f, border[i], 1.8f, 0.03f, gridTexture);
    drawRect(target, border[i], 0.0f, 0.03f, 1.8f, gridTexture);
  }

  const float columns[] = {-0.45f, 0.0f, 0.45f};
  for (int i = 0; i < 3; ++i) {
    drawRect(target, columns[i], 0.0f, 0.02f, 1.5f, gridTexture);
  }

  const float rows[] = {-0.4f, 0.0f, 0.4f};
  for (int i = 0; i < 3; ++i) {
    drawRect(target, 0.0f, rows[i], 1.5f, 0.02f, gridTexture);
  }
}

static void preloadTexture(int sceneId, const char *objectName,  const char *textureName) {
  mod_vec3 position = {10000.0f, -10000.0f, 10000.0f};
  mod_attribute attributes[2];
  mod_attr_string(&attributes[0], "texture", textureName);
  mod_attr_vec3(&attributes[1], "position", &position);

  mod_optional_int placeholder;
  mod_makeObject(&placeholder, sceneId, objectName, attributes, 2);
}

static void clearWhileLookingAt(unsigned int target, int clearButton) {
  static int wasPressed = 0;
  mod_texture_hit hit;
  game_getLookAtTextureHit(&hit);

  const int pressed = mod_isKeyDown('E');
  if (pressed && !wasPressed && hit.present && hit.objectId == clearButton) {
    drawWhiteboard(target);
    modprint("whiteboard: cleared\n");
  }
  wasPressed = pressed;
}

static void drawWhilePressed(unsigned int target, int board) {
  mod_texture_hit hit;
  game_getLookAtTextureHit(&hit);
  if (hit.present) {
    modprint("whiteboard: lookat: %d\n", hit.objectId);
  }else{
    modprint("whiteboard: not looking at anything\n");
  }
  if (hit.present && hit.objectId == board && mod_isMouseButtonDown(0)) {
    const float x = hit.u * 2.0f - 1.0f;
    const float y = hit.v * 2.0f - 1.0f;
    const mod_texture_rect_options markerOptions = {
        .texture = gridTexture,
        .opacity = 0.5f,
    };
    game_drawTextureRectOpacity(target, x, y, 0.06f, 0.06f,
                                &markerOptions);

    modprint("whiteboard: drawing onto the whiteboard u=%f v=%f  x=%f =%f\n", hit.u, hit.v, x, y);

  }
}

int main(void) {
  mod_optional_int owner;
  game_getScriptOwner(&owner);
  if (!owner.present) {
    modprint("whiteboard: script has no owning whiteboard object\n");
    return 1;
  }

  const int sceneId = mod_listSceneId(owner.value);
  mod_optional_int board;
  mod_getGameObjectByName(&board, "mesh-474732043/board", sceneId);
  if (!board.present) {
    modprint("whiteboard: could not find board submodel in scene %d\n", sceneId);
    return 1;
  }
  mod_optional_int clearButton;
  mod_getGameObjectByName(&clearButton, "mesh-474732043/clear", sceneId);
  if (!clearButton.present) {
    modprint("whiteboard: could not find clear submodel in scene %d\n", sceneId);
    return 1;
  }

  const char *textureName = "cvm-city-whiteboard";
  const unsigned int textureId = game_createTexture(textureName, 1000, 1000);

  preloadTexture(sceneId, "cvm-whiteboard-white-source", whiteTexture);
  preloadTexture(sceneId, "cvm-whiteboard-grid-source", gridTexture);

  mod_attribute texture;
  mod_attr_string(&texture, "texture", textureName);
  mod_setObjectAttr(board.value, &texture);
  modprint("whiteboard: attached texture to board object %d\n", board.value);

  drawWhiteboard(textureId);

  while (1) {
    clearWhileLookingAt(textureId, clearButton.value);
    drawWhilePressed(textureId, board.value);
    mod_yield();
  }
}



int main(void){

  mod_showDialog("hey you're starting this quest");

  while(1){

  }
}