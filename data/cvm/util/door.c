#include <afterworld.h>

float sqrtf(float x){
    if (x <= 0.0f){
        return 0.0f;
    }
    float guess = x > 1.0f ? x : 1.0f;
    for (int i = 0; i < 10; i++){
        guess = (guess + x / guess) * 0.5f;
    }
    return guess;
}

float calcDistance(mod_vec3* pos1, mod_vec3* pos2){
  modprint("script owner pos1: %f, %f, %f\n", pos1->x, pos1->y, pos1->z);
  modprint("script owner pos2: %f, %f, %f\n", pos2->x, pos2->y, pos2->z);

  return sqrtf(
    ((pos1->x - pos2->x) * (pos1->x - pos2->x)) + 
    ((pos1->y - pos2->y) * (pos1->y - pos2->y)) + 
    ((pos1->z - pos2->z) * (pos1->z - pos2->z))
  );
}


int isDoorOpen = 0;
int shouldDoorOpen = 0;
int shouldDoorClose = 0;
double initialOpenTime = 0;
double initialCloseTime = 0;


int main(void) {

  int hasOriginalPosition = 0;
  mod_vec3 originalPosition;
  originalPosition.x = 0.f;
  originalPosition.y = 0.f;
  originalPosition.z = 0.f;

  while (1) {
    
    mod_optional_int scriptOwner;
    scriptOwner.present = 0;
    scriptOwner.value = 0;
    game_getScriptOwner(&scriptOwner);

    if (scriptOwner.present){
      if (!hasOriginalPosition){
        mod_getGameObjectPos(&originalPosition, scriptOwner.value, 1, 0);
        hasOriginalPosition = 1;
      }

      modprint("script owner id: %d\n", scriptOwner.value);


      int playerIndex = game_getDefaultPlayerIndex();

      mod_optional_int value;
      value.present = 0;
      value.value = 0;


      mod_vec3 playerPos;
      playerPos.x = 0.f;
      playerPos.y = 0.f;
      playerPos.z = 0.f;

      mod_vec3 doorPos;
      doorPos.x = 0.f;
      doorPos.y = 0.f;
      doorPos.z = 0.f;


      if(game_getEntityPositionByPlayerIndex(&playerPos, playerIndex)){
        //modprint("script owner player pos: %d, %d, %d", (int)playerPos.x, (int)playerPos.y, (int)playerPos.z);
        

        mod_getGameObjectPos(&doorPos, scriptOwner.value, 1, "vm-door.c");

        float distance = calcDistance(&originalPosition, &playerPos);
        if (distance < 10 && !isDoorOpen && !shouldDoorOpen){
          initialOpenTime = mod_timeSeconds(0);
          shouldDoorOpen = 1;
          modprint("door start open");
          game_playMixedSound("ball/jump", &originalPosition);
        }
        if (distance > 10 && isDoorOpen && !shouldDoorClose){
          initialCloseTime = mod_timeSeconds(0);
          shouldDoorClose = 1;
          modprint("door start close");
          game_playMixedSound("ball/jump", &originalPosition);

        }

        if (shouldDoorOpen){
          float doorDuration = 2.f;

          float currentTime = mod_timeSeconds(0);
          float elapsedTime = currentTime - initialOpenTime;

          mod_vec3 newPos;
          newPos.x = originalPosition.x;
          newPos.y = originalPosition.y;
          newPos.z = originalPosition.z;

          float ratioRaised = elapsedTime / doorDuration;
          if (ratioRaised > 1.f){
            ratioRaised = 1.f;
          }
          newPos.y += ratioRaised * 5.f;
          mod_setGameObjectPosition(scriptOwner.value, &newPos, 1, 0);

          if (elapsedTime > doorDuration){
            isDoorOpen = 1;
            shouldDoorOpen = 0;
            modprint("door finish open\n");
          }   
        }

        if (shouldDoorClose){
          float doorDuration = 2.f;

          float currentTime = mod_timeSeconds(0);
          float elapsedTime = currentTime - initialCloseTime;

          mod_vec3 newPos;
          newPos.x = originalPosition.x;
          newPos.y = originalPosition.y;
          newPos.z = originalPosition.z;

          float ratioRaised = 1.f - (elapsedTime / doorDuration);
          if (ratioRaised < 0.f){
            ratioRaised = 0.f;
          }
          newPos.y += ratioRaised * 5.f;
          mod_setGameObjectPosition(scriptOwner.value, &newPos, 1, 0);

          if (elapsedTime > doorDuration){
            isDoorOpen = 0;
            shouldDoorClose = 0;
            modprint("door finish close\n");
          }   
        }


        /*mod_vec3 newPos;
        newPos.x = originalPosition.x;
        newPos.y = originalPosition.y;
        newPos.z = originalPosition.z;

        float ratioRaised = 1.f - (distance / 5.f);
        if (ratioRaised < 0){
          ratioRaised = 0.f;
        }
        modprint("vm ratio: %f\n", ratioRaised);

        float amountRaised = 10.f * ratioRaised;
        newPos.y = newPos.y + amountRaised;

        mod_setGameObjectPosition(scriptOwner.value, &newPos, 1, 0);*/

      }
    }

    mod_yield();
  }
}
