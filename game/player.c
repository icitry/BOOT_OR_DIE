#include "rules.h"

void move_player(struct game *game, input_bits input) {
    struct player *player = &game->player;

    if (input & IN_LEFT) {
        player->angle = (int32_t)(((uint32_t)player->angle - 8u) & (TURN - 1));
    }

    if (input & IN_RIGHT) {
        player->angle = (player->angle + 8) & (TURN - 1);
    }

    if (input & (IN_FORWARD | IN_BACK)) {
        player->move_ticks = 5;
        player->move_sign = input & IN_FORWARD ? 1 : -1;
    }

    if (player->move_ticks > 0) {
        fixed speed = player->move_sign * (ONE / 13);
        slide(&game->map, &player->x, &player->y, fixed_mul(fixed_cos(player->angle), speed),
              fixed_mul(fixed_sin(player->angle), speed), ONE / 5);
        --player->move_ticks;
    }
}

void hurt_player(struct game *game, int32_t damage, fixed source_x, fixed source_y) {
    struct player *player = &game->player;
    if (game->state != PLAYING || damage <= 0 || player->health <= 0) {
        return;
    }

    player->health -= damage;
    if (player->health < 0) {
        player->health = 0;
    }

    game->hud.damage_flash = 18;
    game->hud.damage_angle = angle_to(source_x - player->x, source_y - player->y);
}
