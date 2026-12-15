#include <afterworld.h>

static float waypointAbs(float value) {
  return value < 0.0f ? -value : value;
}

static int validScreenCoordinate(float value) {
  return value == value && value > -1000000.0f && value < 1000000.0f;
}

static void waypointDistanceText(char *text, unsigned int distance) {
  char digits[10];
  unsigned int count = 0;
  unsigned int i = 0;
  do {
    digits[count++] = '0' + distance % 10;
    distance /= 10;
  } while (distance && count < sizeof(digits));
  while (count) {
    text[i++] = digits[--count];
  }
  text[i] = '\0';
}

static void drawWaypoint(const mod_vec3 *position, const mod_vec3 *playerPosition,
                         int drawDistance, const float *percentage) {
  mod_vec3 ndi;
  mod_positionToNdi(&ndi, position, 0);
  if (!validScreenCoordinate(ndi.x) || !validScreenCoordinate(ndi.y) ||
      !validScreenCoordinate(ndi.z)) {
    return;
  }

  if (ndi.z < 0.0f) {
    float x = waypointAbs(ndi.x);
    float y = waypointAbs(ndi.y);
    float smaller = x < y ? x : y;
    if (smaller > 0.0f) {
      ndi.x = -ndi.x / smaller;
      ndi.y = -ndi.y / smaller;
    } else if (x > 0.0f || y > 0.0f) {
      ndi.x = x > 0.0f ? (ndi.x > 0.0f ? -2.0f : 2.0f) : 0.0f;
      ndi.y = y > 0.0f ? (ndi.y > 0.0f ? -2.0f : 2.0f) : 0.0f;
    } else {
      ndi.y = -2.0f;
    }
  }

  int offscreen = ndi.x > 1.0f || ndi.x < -1.0f ||
                  ndi.y > 1.0f || ndi.y < -1.0f;
  if (offscreen) {
    float x = waypointAbs(ndi.x);
    float y = waypointAbs(ndi.y);
    float largest = x > y ? x : y;
    ndi.x = ndi.x / largest * 0.95f;
    ndi.y = ndi.y / largest * 0.95f;
  }

  mod_drawText("+", ndi.x, ndi.y, 10);
  if (offscreen) {
    return;
  }

  if (drawDistance && playerPosition) {
    float x = position->x - playerPosition->x;
    float y = position->y - playerPosition->y;
    float z = position->z - playerPosition->z;
    float distance = gameutil_sqrtf(x * x + y * y + z * z);
    if (distance >= 0.0f && distance < 1000000000.0f) {
      char text[11];
      waypointDistanceText(text, (unsigned int)distance);
      mod_drawText(text, ndi.x, ndi.y - 0.04f, 10);
    }
  }

  if (percentage) {
    float value = *percentage;
    if (value < 0.0f) value = 0.0f;
    if (value > 1.0f) value = 1.0f;
    if (value == value) {
      char bar[] = "[..........]";
      int filled = (int)(value * 10.0f);
      for (int i = 0; i < filled; ++i) {
        bar[i + 1] = '#';
      }
      mod_drawText(bar, ndi.x - 0.08f, ndi.y - 0.08f, 10);
    }
  }
}

int main(void) {
  const mod_vec3 waypoint = {0.0f, 2.0f, 0.0f};
  const float percentage = 0.3f;

  while (1) {
    mod_vec3 playerPosition;
    int playerIndex = game_getDefaultPlayerIndex();
    int hasPlayer = game_getEntityPositionByPlayerIndex(&playerPosition, playerIndex);
    drawWaypoint(&waypoint, hasPlayer ? &playerPosition : 0, 1, &percentage);
    modprint("drawing waypoint\n");
      
    mod_yield();
  }
}
