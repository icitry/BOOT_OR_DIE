#include "rules.h"

static fixed player_distance(const struct player *player, const struct enemy *enemy) {
    return fixed_abs(player->x - enemy->x) + fixed_abs(player->y - enemy->y);
}

void update_navigation(struct game *game) {
    map_distances(&game->map, cell_at(game->player.x, game->player.y), false, game->navigation);
}

static void pursue(const struct game *game, struct enemy *enemy, bool sees_player, fixed distance) {
    fixed target_x = game->player.x, target_y = game->player.y;

    if (!sees_player) {
        int32_t cell = cell_at(enemy->x, enemy->y);
        int32_t closer = closer_cell(game->navigation, cell);
        if (closer == cell) {
            return;
        }

        target_x = closer % MAP_W * ONE + ONE / 2;
        target_y = closer / MAP_W * ONE + ONE / 2;
    }

    fixed dx = target_x - enemy->x, dy = target_y - enemy->y;
    fixed length = fixed_abs(dx) + fixed_abs(dy);
    if (!length) {
        return;
    }

    dx = fixed_div(dx, length);
    dy = fixed_div(dy, length);

    if (sees_player && enemy->kind != ENEMY_WEAK && distance < 5 * ONE) {
        if (distance > 2 * ONE) {
            fixed direction = ((game->ticks / 120 + (uint32_t)enemy->kind) & 1u) ? 1 : -1;
            fixed turn_x = -dy * direction;
            dy = dx * direction;
            dx = turn_x;
        } else if (distance < 2 * ONE) {
            dx = -dx;
            dy = -dy;
        }
    }

    fixed speed = enemy->kind == ENEMY_WEAK
                      ? ONE / 23
                      : (enemy->kind == ENEMY_BOSS ? ONE / (33 - enemy->phase * 5) : ONE / 34);
    slide(&game->map, &enemy->x, &enemy->y, fixed_mul(dx, speed), fixed_mul(dy, speed), ONE / 5);
}

static void move_enemy(const struct game *game, struct enemy *enemy, bool sees_player,
                       fixed distance) {
    if (enemy->dash_ticks > 0) {
        fixed before_x = enemy->x, before_y = enemy->y;
        slide(&game->map, &enemy->x, &enemy->y, enemy->dash_x, enemy->dash_y, ONE / 4);
        --enemy->dash_ticks;
        if (enemy->x == before_x && enemy->y == before_y) {
            enemy->dash_ticks = 0;
        }
    } else if (enemy->kind != ENEMY_WEAK || distance >= ONE * 3 / 4) {
        pursue(game, enemy, sees_player, distance);
    }
}

static void fire_volley(struct game *game, struct enemy *enemy) {
    int32_t aim = angle_to(game->player.x - enemy->x, game->player.y - enemy->y);
    bool boss = enemy->kind == ENEMY_BOSS;
    int32_t spread = boss && enemy->phase >= 2 ? 1 : 0;

    for (int32_t shot = -spread; shot <= spread; ++shot) {
        spawn_bolt(game, enemy, aim + shot * 12);
    }

    ++enemy->shots;
    enemy->cooldown = boss ? 86 - enemy->phase * 12 : 65;

    if (boss && enemy->phase >= 2 && (enemy->phase == 3 || (enemy->shots & 1))) {
        enemy->dash_ticks = 16;
        enemy->dash_x = fixed_mul(fixed_cos(aim), ONE / 9);
        enemy->dash_y = fixed_mul(fixed_sin(aim), ONE / 9);
    }
}

static void attack(struct game *game, struct enemy *enemy, bool sees_player) {
    if (sees_player && !enemy->melee_cooldown &&
        player_distance(&game->player, enemy) < ONE * 3 / 4) {
        hurt_player(game, enemy->kind == ENEMY_BOSS ? 12 : 8, enemy->x, enemy->y);
        enemy->melee_cooldown = 35;
    }

    if (enemy->kind == ENEMY_WEAK) {
        return;
    }

    if (enemy->windup > 0) {
        if (--enemy->windup == 0 && sees_player) {
            fire_volley(game, enemy);
        }
    } else if (sees_player && !enemy->cooldown) {
        enemy->windup = enemy->kind == ENEMY_BOSS ? 28 - enemy->phase * 3 : 22;
    }
}

static void tick_enemy(struct game *game, struct enemy *enemy) {
    if (enemy->hp <= 0) {
        return;
    }

    if (enemy->flash > 0) {
        --enemy->flash;
    }

    if (enemy->melee_cooldown > 0) {
        --enemy->melee_cooldown;
    }

    if (enemy->kind == ENEMY_BOSS && !game->boss_awake) {
        return;
    }

    if (enemy->cooldown > 0) {
        --enemy->cooldown;
    }

    const struct player *player = &game->player;
    fixed distance = player_distance(player, enemy);
    bool sees_player = has_sight(&game->map, enemy->x, enemy->y, player->x, player->y);
    if ((sees_player && distance < 16 * ONE) || enemy->kind == ENEMY_BOSS) {
        enemy->awake = true;
    }

    if (enemy->awake) {
        move_enemy(game, enemy, sees_player, distance);
        attack(game, enemy, sees_player);
    }
}

void update_enemies(struct game *game) {
    for (int32_t i = 0; i < game->enemy_count && game->player.health > 0; ++i) {
        tick_enemy(game, &game->enemies[i]);
    }
}
