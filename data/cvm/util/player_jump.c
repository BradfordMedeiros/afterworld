#include <afterworld.h>

int main(void) {
  double next_jump = mod_timeSeconds(0) + 2.0;
  const mod_vec3 impulse = {0.0f, 119.0f, 0.0f};

  while (1) {
    double now = mod_timeSeconds(0);
    if (now >= next_jump) {
      int player_index = game_getDefaultPlayerIndex();
      mod_optional_int player;
      game_getEntityForPlayerIndex(&player, player_index);
      if (player.present) {
        modprint("player_jump: Applying jump impulse to player %d.\n", player.value);
        modprint("vm: playerIndex: script: player index: %d\n", player.value);
        game_applyImpulseAffectMovement(player.value, &impulse);
      } else {
        modprint("player_jump: Cannot jump: no active player for index %d.\n", player_index);
        modprint("vm: playerIndex: script: player index absent\n");
      }
      next_jump = now + 2.0;
    }
    mod_yield();
  }
}
