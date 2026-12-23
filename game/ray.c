#include "map.h"

enum { FAR = 64 * ONE };

struct ray_hit cast_ray(const struct map *map, fixed x, fixed y, fixed dx, fixed dy) {
    struct ray_hit hit = {.distance = FAR, .tile = WALL};
    int32_t map_x, map_y, step_x, step_y, steps;
    fixed delta_x, delta_y, side_x, side_y, distance = 0, impact;
    if ((!dx && !dy) || x < 0 || y < 0 || x >= MAP_W * ONE || y >= MAP_H * ONE) {
        return hit;
    }

    map_x = x / ONE;
    map_y = y / ONE;
    step_x = dx < 0 ? -1 : 1;
    step_y = dy < 0 ? -1 : 1;

    delta_x = fixed_abs(dx) < ONE / 64 ? FAR : fixed_div(ONE, fixed_abs(dx));
    delta_y = fixed_abs(dy) < ONE / 64 ? FAR : fixed_div(ONE, fixed_abs(dy));
    side_x = fixed_mul(dx < 0 ? x - map_x * ONE : (map_x + 1) * ONE - x, delta_x);
    side_y = fixed_mul(dy < 0 ? y - map_y * ONE : (map_y + 1) * ONE - y, delta_y);

    if (!dx) {
        side_x = FAR;
    }

    if (!dy) {
        side_y = FAR;
    }

    for (steps = 0; steps < MAP_W * MAP_H; ++steps) {
        if (side_x < side_y) {
            distance = side_x;
            side_x += delta_x;
            map_x += step_x;
            hit.side = 0;
        } else {
            distance = side_y;
            side_y += delta_y;
            map_y += step_y;
            hit.side = 1;
        }

        if (distance > FAR) {
            return hit;
        }

        enum tile_kind tile = tile_at(map, map_x, map_y);
        if (tile != FLOOR) {
            hit.tile = tile;
            break;
        }
    }

    if (steps == MAP_W * MAP_H) {
        return hit;
    }

    hit.distance = distance < ONE / 32 ? ONE / 32 : distance;
    hit.map_x = map_x;
    hit.map_y = map_y;
    impact = hit.side ? x + fixed_mul(distance, dx) : y + fixed_mul(distance, dy);

    // The low 16 bits give the position within the tile, including on negative axes.
    hit.tex_x = (int32_t)(((uint32_t)impact & (ONE - 1u)) / (ONE / 32));
    if ((!hit.side && dx > 0) || (hit.side && dy < 0)) {
        hit.tex_x = 31 - hit.tex_x;
    }

    return hit;
}

bool has_sight(const struct map *map, fixed x0, fixed y0, fixed x1, fixed y1) {
    return cast_ray(map, x0, y0, x1 - x0, y1 - y0).distance >= ONE;
}
