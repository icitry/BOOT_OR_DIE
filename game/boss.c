#include "rules.h"

#include <stddef.h>

static int32_t boss_index(const struct game *game) {
    for (int32_t i = 0; i < game->enemy_count; ++i) {
        if (game->enemies[i].kind == ENEMY_BOSS) {
            return i;
        }
    }

    return -1;
}

const struct enemy *find_boss(const struct game *game) {
    int32_t index = boss_index(game);
    return index < 0 ? NULL : &game->enemies[index];
}

int32_t guards_alive(const struct game *game) {
    int32_t alive = 0;

    for (int32_t i = 0; i < game->enemy_count; ++i) {
        const struct enemy *enemy = &game->enemies[i];
        if (enemy->kind != ENEMY_BOSS && enemy->hp > 0) {
            ++alive;
        }
    }

    return alive;
}

static int32_t boss_phase(const struct enemy *boss) {
    if (boss->hp <= 0) {
        return 0;
    }

    if (boss->hp * 3 <= boss->max_hp) {
        return 3;
    }

    if (boss->hp * 3 <= boss->max_hp * 2) {
        return 2;
    }

    return 1;
}

void update_boss(struct game *game) {
    if (guards_alive(game)) {
        return;
    }

    int32_t index = boss_index(game);
    if (index < 0) {
        return;
    }

    struct enemy *boss = &game->enemies[index];
    game->boss_awake = true;

    int32_t phase = boss_phase(boss);
    if (boss->phase != phase) {
        boss->phase = phase;
        boss->cooldown = 10;
        boss->awake = true;
    }

    if (boss->hp <= 0) {
        game->state = VICTORY;
        game->victory_ticks = 0;
        game->player.move_ticks = 0;
    }
}
