#include "../generated/wall_pixels.h"
#include "art.h"
#include "draw.h"

static void draw_backdrop(struct canvas *canvas) {
    const int32_t horizon = VIEW_H / 2;

    for (int32_t y = 0; y < VIEW_H; ++y) {
        uint32_t color = y < horizon ? shade(0x243048, 115 + y) : shade(0x39404a, 90 + y - horizon);
        fill_rect(canvas, 0, y, BOD_W, 1, color);
    }
}

static void draw_wall(struct canvas *canvas, int32_t x, struct ray_hit hit) {
    int32_t height = (int32_t)((int64_t)VIEW_H * ONE / hit.distance);
    int32_t wall_top = (VIEW_H - height) / 2, wall_bottom = wall_top + height;
    int32_t top = wall_top < 0 ? 0 : wall_top;
    int32_t bottom = wall_bottom > VIEW_H ? VIEW_H : wall_bottom;
    int32_t light = 230 - hit.distance / 4096 - (hit.side ? 28 : 0);
    if (light < 45) {
        light = 45;
    }

    const uint32_t *texture = wall_pixels[hit.tile - WALL];
    for (int32_t y = top; y < bottom; ++y) {
        int32_t tex_y = (y - wall_top) * 32 / height;
        draw_pixel(canvas, x, y, shade(texture[tex_y * 32 + hit.tex_x], light));
    }
}

void render_world(const struct game *game, struct canvas *canvas, fixed depth[BOD_W]) {
    const struct player *player = &game->player;
    fixed dir_x = fixed_cos(player->angle), dir_y = fixed_sin(player->angle);
    fixed plane_x = fixed_mul(-dir_y, CAMERA_PLANE), plane_y = fixed_mul(dir_x, CAMERA_PLANE);
    draw_backdrop(canvas);

    for (int32_t x = 0; x < BOD_W; ++x) {
        fixed camera = (2 * x + 1) * ONE / BOD_W - ONE;
        struct ray_hit hit =
            cast_ray(&game->map, player->x, player->y, dir_x + fixed_mul(plane_x, camera),
                     dir_y + fixed_mul(plane_y, camera));
        depth[x] = hit.distance;
        draw_wall(canvas, x, hit);
    }
}
