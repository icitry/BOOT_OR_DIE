#include "../generated/gun_pixels.h"
#include "draw.h"

#include <stddef.h>

void draw_status_bar(const struct game *game, struct canvas *canvas) {
    const int32_t text_y = VIEW_H + (BOD_H - VIEW_H - FONT_HEIGHT) / 2;
    fill_rect(canvas, 0, VIEW_H, BOD_W, BOD_H - VIEW_H, 0x141a24);
    value_centered(canvas, BOD_W / 6, text_y, "HP", game->player.health,
                   game->player.health < 30 ? 0xff5b55 : 0xd8e6d9);
    value_centered(canvas, BOD_W / 2, text_y, "AMMO", game->player.ammo,
                   game->player.ammo < 6 ? 0xf2a544 : 0xd8e6d9);
    value_centered(canvas, BOD_W * 5 / 6, text_y, "GUARDS", guards_alive(game), 0xf2a544);
}

void draw_minimap(const struct game *game, struct canvas *canvas) {
    const int32_t tile_size = 2, margin = 4;
    const int32_t map_width = MAP_W * tile_size, map_height = MAP_H * tile_size;
    const int32_t map_left = BOD_W - map_width - 2 * margin, map_top = 2 * margin;

    fill_rect(canvas, map_left - margin, map_top - margin, map_width + 2 * margin,
              map_height + 2 * margin, 0x69868f);
    fill_rect(canvas, map_left - margin + 1, map_top - margin + 1, map_width + 2 * margin - 2,
              map_height + 2 * margin - 2, 0x141a24);

    for (int32_t row = 0; row < MAP_H; ++row) {
        for (int32_t col = 0; col < MAP_W; ++col) {
            enum tile_kind tile = tile_at(&game->map, col, row);
            uint32_t color = tile == DOOR ? 0xf2a544 : (tile == FLOOR ? 0x172230 : 0x435369);
            fill_rect(canvas, map_left + col * tile_size, map_top + row * tile_size, tile_size,
                      tile_size, color);
        }
    }

    int32_t player_x = map_left + (int32_t)((int64_t)game->player.x * tile_size / ONE);
    int32_t player_y = map_top + (int32_t)((int64_t)game->player.y * tile_size / ONE);
    int32_t heading_x =
        player_x + fixed_mul(fixed_cos(game->player.angle), tile_size * ONE * 2) / ONE;
    int32_t heading_y =
        player_y + fixed_mul(fixed_sin(game->player.angle), tile_size * ONE * 2) / ONE;
    fill_rect(canvas, player_x - 1, player_y - 1, 3, 3, 0x73eed2);
    draw_line(canvas, player_x, player_y, heading_x, heading_y, 0xffe6a3);
}

void draw_boss_bar(const struct enemy *boss, struct canvas *canvas) {
    const int32_t bar_width = BOD_W / 2, bar_left = (BOD_W - bar_width) / 2;
    value_centered(canvas, BOD_W / 2, 6, "GUARDIAN / PHASE", boss->phase, 0xf2a544);
    fill_rect(canvas, bar_left, 17, bar_width, 4, 0x382a32);
    fill_rect(canvas, bar_left, 17, boss->hp * bar_width / boss->max_hp, 4, 0xcb7748);
}

void draw_reticle(const struct game *game, struct canvas *canvas) {
    uint32_t color = game->hud.hit_flash ? 0xf2a544 : 0xd8e6d9;
    draw_line(canvas, 157, VIEW_H / 2, 163, VIEW_H / 2, color);
    draw_line(canvas, 160, VIEW_H / 2 - 3, 160, VIEW_H / 2 + 3, color);
}

void draw_weapon(const struct game *game, struct canvas *canvas) {
    int32_t gun_x = (BOD_W - GUN_WIDTH) / 2;
    int32_t gun_y = VIEW_H - GUN_HEIGHT + game->hud.recoil;

    for (int32_t row = 0; row < GUN_HEIGHT && gun_y + row < VIEW_H; ++row) {
        for (int32_t col = 0; col < GUN_WIDTH; ++col) {
            uint32_t pixel = gun_pixels[row * GUN_WIDTH + col];
            blend_pixel(canvas, gun_x + col, gun_y + row, pixel & 0xffffff, pixel >> 24);
        }
    }

    if (game->hud.recoil > 2) {
        fill_rect(canvas, 151, gun_y - 14, 18, 14, 0xf2a544);
        fill_rect(canvas, 157, gun_y - 20, 6, 23, 0xffe5a0);
    }
}

static void tint_damage(struct canvas *canvas) {
    const int32_t cols = canvas->width < BOD_W ? canvas->width : BOD_W;
    const int32_t rows = canvas->height < VIEW_H ? canvas->height : VIEW_H;

    for (int32_t y = 0; y < rows; ++y) {
        for (int32_t x = 0; x < cols; ++x) {
            const size_t index = (size_t)y * (size_t)canvas->width + (size_t)x;
            const uint32_t pixel = canvas->pixels[index];
            const uint32_t red = (((pixel >> 16) & 255) * 3 + 255) / 4;
            const uint32_t green = (((pixel >> 8) & 255) * 3 + 35) / 4;
            const uint32_t blue = ((pixel & 255) * 3 + 30) / 4;
            canvas->pixels[index] = (red << 16) | (green << 8) | blue;
        }
    }
}

void draw_damage(const struct game *game, struct canvas *canvas) {
    const uint32_t red = 0xff5b55;
    const int32_t center_x = BOD_W / 2, center_y = VIEW_H / 2;
    uint32_t heading =
        ((uint32_t)game->hud.damage_angle - (uint32_t)game->player.angle + TURN / 8) & (TURN - 1);
    int32_t sector = heading / (TURN / 4);

    if (game->hud.damage_flash >= 15) {
        tint_damage(canvas);
    }

    if (sector == 0) {
        fill_rect(canvas, 0, 0, BOD_W, 6, red);
        for (int32_t width = 0; width < 9; ++width) {
            draw_line(canvas, center_x - width, 12 + width, center_x + width, 12 + width, red);
        }
    } else if (sector == 1) {
        fill_rect(canvas, BOD_W - 6, 0, 6, VIEW_H, red);
        for (int32_t width = 0; width < 9; ++width) {
            draw_line(canvas, 307 - width, center_y - width, 307 - width, center_y + width, red);
        }
    } else if (sector == 2) {
        fill_rect(canvas, 0, VIEW_H - 6, BOD_W, 6, red);
        for (int32_t width = 0; width < 9; ++width) {
            draw_line(canvas, center_x - width, VIEW_H - 13 - width, center_x + width,
                      VIEW_H - 13 - width, red);
        }
    } else {
        fill_rect(canvas, 0, 0, 6, VIEW_H, red);
        for (int32_t width = 0; width < 9; ++width) {
            draw_line(canvas, 12 + width, center_y - width, 12 + width, center_y + width, red);
        }
    }
}

void draw_notices(const struct game *game, struct canvas *canvas) {
    if (game->hud.pickup_flash) {
        const char *label = game->hud.pickup_kind == PICK_HEALTH ? "+ HEALTH" : "+ AMMO";
        text_centered(canvas, BOD_W / 2, VIEW_H - 49, label, 0x73eed2, 1);
    }

    if (game->hud.empty_flash) {
        text_centered(canvas, BOD_W / 2, VIEW_H - 61, "NO AMMO - FIND A PACK", 0xf2a544, 1);
    } else if (game->hud.shield_flash) {
        text_centered(canvas, BOD_W / 2, VIEW_H - 61, "GUARDIAN SHIELDED", 0x73eed2, 1);
    }
}
