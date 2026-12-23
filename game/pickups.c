#include "rules.h"

void add_pickup(struct game *game, fixed x, fixed y, enum pickup_kind kind, int32_t amount) {
    if (amount <= 0 || !can_stand(&game->map, x, y, ONE / 8)) {
        return;
    }

    for (int32_t i = 0; i < MAX_PICKUPS; ++i) {
        if (!game->pickups[i].active) {
            game->pickups[i] =
                (struct pickup){.x = x, .y = y, .kind = kind, .amount = amount, .active = true};
            return;
        }
    }
}

static bool can_collect(const struct player *player, const struct pickup *pickup) {
    fixed dx = pickup->x - player->x, dy = pickup->y - player->y;
    return pickup->active && (int64_t)dx * dx + (int64_t)dy * dy <= (int64_t)ONE * ONE / 3;
}

void collect_pickups(struct game *game) {
    struct player *player = &game->player;

    for (int32_t i = 0; i < MAX_PICKUPS; ++i) {
        struct pickup *pickup = &game->pickups[i];
        if (!can_collect(player, pickup)) {
            continue;
        }

        bool health = pickup->kind == PICK_HEALTH;
        int32_t *supply = health ? &player->health : &player->ammo;
        int32_t limit = health ? MAX_HEALTH : MAX_AMMO;
        if (*supply >= limit) {
            continue;
        }

        int32_t missing = limit - *supply;
        *supply += pickup->amount < missing ? pickup->amount : missing;
        pickup->active = false;

        game->hud.pickup_flash = 45;
        game->hud.pickup_kind = pickup->kind;
    }
}
