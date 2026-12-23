#include "rules.h"

void spawn_bolt(struct game *game, const struct enemy *enemy, int32_t angle) {
    bool boss = enemy->kind == ENEMY_BOSS;
    fixed speed = boss ? ONE / 9 : ONE / 10;

    for (int32_t i = 0; i < MAX_PROJECTILES; ++i) {
        if (game->projectiles[i].life == 0) {
            game->projectiles[i] = (struct projectile){
                .x = enemy->x,
                .y = enemy->y,
                .dx = fixed_mul(fixed_cos(angle), speed),
                .dy = fixed_mul(fixed_sin(angle), speed),
                .source_x = enemy->x,
                .source_y = enemy->y,
                .life = 210,
                .damage = boss ? 6 + enemy->phase : 7,
                .kind = boss ? BOSS_BOLT : GUARD_BOLT,
            };
            return;
        }
    }
}

static bool hits_player(const struct projectile *bolt, const struct player *player) {
    fixed dx = bolt->x - player->x, dy = bolt->y - player->y;
    const fixed hit_radius = ONE / 3;
    return (int64_t)dx * dx + (int64_t)dy * dy < (int64_t)hit_radius * hit_radius;
}

static void fly_bolt(struct game *game, struct projectile *bolt) {
    fixed speed_x = fixed_abs(bolt->dx), speed_y = fixed_abs(bolt->dy);
    int32_t steps = (speed_x > speed_y ? speed_x : speed_y) / (ONE / 12) + 1;
    if (steps > 256) {
        bolt->life = 0;
        return;
    }

    fixed step_x = bolt->dx / steps, step_y = bolt->dy / steps;
    --bolt->life;

    for (int32_t step = 0; step < steps; ++step) {
        bolt->x += step_x;
        bolt->y += step_y;

        if (!can_stand(&game->map, bolt->x, bolt->y, ONE / 12)) {
            bolt->life = 0;
            return;
        }

        if (hits_player(bolt, &game->player)) {
            hurt_player(game, bolt->damage, bolt->source_x, bolt->source_y);
            bolt->life = 0;
            return;
        }
    }
}

void update_bolts(struct game *game) {
    for (int32_t i = 0; i < MAX_PROJECTILES && game->player.health > 0; ++i) {
        struct projectile *bolt = &game->projectiles[i];
        if (bolt->life > 0) {
            fly_bolt(game, bolt);
        }
    }
}
