#include "../generated/sprite_pixels.h"
#include "art.h"
#include "draw.h"

enum { MAX_BILLBOARDS = MAX_ENEMIES + MAX_PROJECTILES + MAX_PICKUPS };

enum sprite_tint { NORMAL, HIT, WINDUP, SHIELDED };

struct billboard {
    fixed x, y, size;
    enum sprite_id art;
    bool floating;
    enum sprite_tint tint;
};

static const enum sprite_id enemy_sprites[] = {
    [ENEMY_MEDIUM] = MEDIUM_SPRITE,
    [ENEMY_WEAK] = WEAK_SPRITE,
    [ENEMY_BOSS] = BOSS_SPRITE,
};

static void draw_billboard(const struct game *game, struct canvas *canvas, const fixed *depth,
                           const struct billboard *sprite) {
    const struct player *player = &game->player;
    const fixed dx = sprite->x - player->x, dy = sprite->y - player->y;
    const fixed dir_x = fixed_cos(player->angle), dir_y = fixed_sin(player->angle);
    const fixed forward = fixed_mul(dx, dir_x) + fixed_mul(dy, dir_y);
    if (forward < ONE / 5) {
        return;
    }

    const int32_t height = (int32_t)((int64_t)VIEW_H * sprite->size / forward);
    if (height < 1) {
        return;
    }

    const fixed lateral = fixed_mul(-dx, dir_y) + fixed_mul(dy, dir_x);
    const int32_t offset =
        (int32_t)((int64_t)lateral * (BOD_W / 2) * ONE / ((int64_t)forward * CAMERA_PLANE));
    const int32_t floor_y = VIEW_H / 2 + (int32_t)((int64_t)VIEW_H * ONE / (2 * forward));
    int32_t top = floor_y - height;
    if (sprite->floating) {
        top = VIEW_H / 2 - height / 2;
    }

    int32_t bottom = top + height;
    const int32_t left = BOD_W / 2 + offset - height / 2;
    int32_t right = left + height;
    if (bottom > VIEW_H) {
        bottom = VIEW_H;
    }

    if (right > BOD_W) {
        right = BOD_W;
    }

    int32_t light = sprite->floating ? 256 : 240 - forward / 8192;
    if (light < 100) {
        light = 100;
    }

    for (int32_t x = left < 0 ? 0 : left; x < right; ++x) {
        int32_t tex_x = (x - left) * 32 / height;
        if (forward >= depth[x]) {
            continue;
        }

        for (int32_t y = top < 0 ? 0 : top; y < bottom; ++y) {
            int32_t tex_y = (y - top) * 32 / height;
            const uint32_t pixel = sprite_pixels[sprite->art][tex_y * 32 + tex_x];
            const uint32_t alpha = pixel >> 24;
            if (!alpha) {
                continue;
            }

            uint32_t color = shade(pixel & 0xffffff, light);
            if (sprite->tint == HIT) {
                color = 0xffe5a0;
            }

            if (sprite->tint == WINDUP && ((game->ticks / 3) & 1u)) {
                color = shade(0xff754f, light);
            }

            if (sprite->tint == SHIELDED && ((game->ticks / 8) & 1u)) {
                color = shade(0x73eed2, light);
            }

            blend_pixel(canvas, x, y, color, alpha);
        }
    }
}

static int32_t collect_sprites(const struct game *game, struct billboard sprites[MAX_BILLBOARDS]) {
    int32_t count = 0;

    for (int32_t i = 0; i < game->enemy_count; ++i) {
        const struct enemy *enemy = &game->enemies[i];
        if (enemy->hp <= 0) {
            continue;
        }

        enum sprite_tint tint =
            enemy->flash ? HIT : ((enemy->windup || enemy->dash_ticks) ? WINDUP : NORMAL);
        if (enemy->kind == ENEMY_BOSS && !game->boss_awake) {
            tint = SHIELDED;
        }

        sprites[count++] = (struct billboard){
            .x = enemy->x,
            .y = enemy->y,
            .size = enemy->kind == ENEMY_BOSS ? ONE * 3 / 2
                                              : (enemy->kind == ENEMY_WEAK ? ONE * 3 / 4 : ONE),
            .art = enemy_sprites[enemy->kind],
            .tint = tint,
        };
    }

    for (int32_t i = 0; i < MAX_PICKUPS; ++i) {
        const struct pickup *pickup = &game->pickups[i];
        if (pickup->active) {
            sprites[count++] = (struct billboard){
                .x = pickup->x,
                .y = pickup->y,
                .size = ONE / 2,
                .art = pickup->kind == PICK_HEALTH ? HEALTH_SPRITE : AMMO_SPRITE,
            };
        }
    }

    for (int32_t i = 0; i < MAX_PROJECTILES; ++i) {
        const struct projectile *bolt = &game->projectiles[i];
        if (bolt->life > 0) {
            sprites[count++] = (struct billboard){
                .x = bolt->x,
                .y = bolt->y,
                .size = ONE / 4,
                .art = bolt->kind == BOSS_BOLT ? BOSS_PROJECTILE_SPRITE : PROJECTILE_SPRITE,
                .floating = true,
            };
        }
    }

    return count;
}

static void sort_sprites(struct billboard *sprites, int32_t count, const struct player *player) {
    fixed distances[MAX_BILLBOARDS];

    for (int32_t i = 0; i < count; ++i) {
        fixed dx = sprites[i].x - player->x, dy = sprites[i].y - player->y;
        distances[i] = fixed_mul(dx, dx) + fixed_mul(dy, dy);
    }

    for (int32_t i = 1; i < count; ++i) {
        struct billboard sorted_sprite = sprites[i];
        fixed depth_value = distances[i];
        int32_t j = i;

        while (j > 0 && distances[j - 1] < depth_value) {
            sprites[j] = sprites[j - 1];
            distances[j] = distances[j - 1];
            --j;
        }

        sprites[j] = sorted_sprite;
        distances[j] = depth_value;
    }
}

void render_sprites(const struct game *game, struct canvas *canvas, const fixed depth[BOD_W]) {
    struct billboard sprites[MAX_BILLBOARDS];
    int32_t count = collect_sprites(game, sprites);
    sort_sprites(sprites, count, &game->player);

    for (int32_t i = 0; i < count; ++i) {
        draw_billboard(game, canvas, depth, &sprites[i]);
    }
}
