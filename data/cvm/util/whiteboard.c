#include <afterworld.h>

static const char *whiteTexture = "./res/textures/white.png";
static const char *gridTexture = "./res/textures/blacktop.jpg";

static void makeTextureName(char *buffer, unsigned int capacity, int id) {
  const char *prefix = "cvm-city-whiteboard-";
  unsigned int length = 0;
  while (prefix[length] != '\0' && length + 1 < capacity) {
    buffer[length] = prefix[length];
    ++length;
  }

  unsigned int value =
      id < 0 ? (unsigned int)(-(id + 1)) + 1 : (unsigned int)id;
  char digits[11];
  unsigned int digitCount = 0;
  do {
    digits[digitCount++] = (char)('0' + (value % 10));
    value /= 10;
  } while (value > 0 && digitCount < sizeof(digits));

  while (digitCount > 0 && length + 1 < capacity) {
    buffer[length++] = digits[--digitCount];
  }
  buffer[length] = '\0';
}

static void drawRect(unsigned int target, float x, float y, float width,
                     float height, const char *texture) {
  const mod_texture_rect_options options = {
      .texture = texture,
      .opacity = 1.0f,
      .tint = {1.0f, 1.0f, 1.0f, 1.0f},
  };
  game_drawTextureRect(target, x, y, width, height, &options);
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
        .tint = {1.0f, 1.0f, 1.0f, 1.0f},
    };
    game_drawTextureRect(target, x, y, 0.06f, 0.06f, &markerOptions);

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
  game_findChildObjBySuffix(&board, owner.value, "board");
  if (!board.present) {
    modprint("whiteboard: could not find board submodel\n");
    return 1;
  }
  mod_optional_int clearButton;
  game_findChildObjBySuffix(&clearButton, owner.value, "clear");
  if (!clearButton.present) {
    modprint("whiteboard: could not find clear submodel\n");
    return 1;
  }

  char textureName[64];
  makeTextureName(textureName, sizeof(textureName), board.value);
  const unsigned int textureId = game_createTexture(textureName, 1000, 1000);

  game_preloadTexture(sceneId, "cvm-whiteboard-white-source", whiteTexture);
  game_preloadTexture(sceneId, "cvm-whiteboard-grid-source", gridTexture);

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



