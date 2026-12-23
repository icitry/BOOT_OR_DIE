#include "rules.h"

#include <stddef.h>

static struct enemy *aim_target(struct game *game) {
    const struct player *player = &game->player;
    fixed dir_x = fixed_cos(player->angle), dir_y = fixed_sin(player->angle);
    fixed wall = cast_ray(&game->map, player->x, player->y, dir_x, dir_y).distance;
    fixed nearest = 8 * ONE;
    struct enemy *target = NULL;

    for (int32_t i = 0; i < game->enemy_count; ++i) {
        struct enemy *enemy = &game->enemies[i];
        if (enemy->hp <= 0) {
            continue;
        }

        fixed dx = enemy->x - player->x, dy = enemy->y - player->y;
        fixed forward = fixed_mul(dx, dir_x) + fixed_mul(dy, dir_y);
        fixed lateral = fixed_abs(fixed_mul(-dx, dir_y) + fixed_mul(dy, dir_x));
        fixed radius = enemy->kind == ENEMY_BOSS ? ONE * 3 / 4 : ONE / 3;
        if (forward <= 0 || forward >= nearest || forward > wall + radius) {
            continue;
        }

        if (lateral > radius + forward / 10 ||
            !has_sight(&game->map, player->x, player->y, enemy->x, enemy->y)) {
            continue;
        }

        if (enemy->kind == ENEMY_BOSS && guards_alive(game)) {
            game->hud.shield_flash = 35;
            continue;
        }

        target = enemy;
        nearest = forward;
    }

    return target;
}

static void hit_enemy(struct game *game, struct enemy *enemy) {
    enemy->hp -= 15;
    enemy->flash = 5;
    enemy->awake = true;
    game->hud.hit_flash = 5;

    if (enemy->hp <= 0) {
        enemy->hp = 0;
        add_pickup(game, enemy->x, enemy->y, PICK_AMMO, 8);
    }
}

void fire_weapon(struct game *game) {
    struct player *player = &game->player;
    if (game->state != PLAYING || player->fire_cooldown > 0) {
        return;
    }

    if (player->ammo <= 0) {
        game->hud.empty_flash = 30;
        return;
    }

    --player->ammo;
    player->fire_cooldown = 12;
    game->hud.recoil = 5;

    struct enemy *target = aim_target(game);
    if (target) {
        hit_enemy(game, target);
    }
}
