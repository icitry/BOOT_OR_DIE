#include "map.h"

static fixed clamp_to_tile(fixed position, int32_t tile) {
    const fixed start = tile * ONE;
    const fixed end = start + ONE;
    if (position < start) {
        return start;
    }

    return position > end ? end : position;
}

bool can_stand(const struct map *map, fixed x, fixed y, fixed radius) {
    if (radius < 0 || radius > ONE || x < radius || y < radius || x > MAP_W * ONE - radius ||
        y > MAP_H * ONE - radius) {
        return false;
    }

    const int32_t left = (x - radius) / ONE;
    const int32_t right = (x + radius) / ONE;
    const int32_t top = (y - radius) / ONE;
    const int32_t bottom = (y + radius) / ONE;

    for (int32_t tile_y = top; tile_y <= bottom; ++tile_y) {
        for (int32_t tile_x = left; tile_x <= right; ++tile_x) {
            if (tile_at(map, tile_x, tile_y) == FLOOR) {
                continue;
            }

            const fixed dx = x - clamp_to_tile(x, tile_x);
            const fixed dy = y - clamp_to_tile(y, tile_y);
            if ((int64_t)dx * dx + (int64_t)dy * dy < (int64_t)radius * radius) {
                return false;
            }
        }
    }

    return true;
}

void slide(const struct map *map, fixed *x, fixed *y, fixed dx, fixed dy, fixed radius) {
    const fixed abs_x = fixed_abs(dx), abs_y = fixed_abs(dy);
    const fixed distance = abs_x > abs_y ? abs_x : abs_y;

    // Test substeps so fast movement cannot cross a wall between collision checks.
    const int32_t steps = distance > ONE / 8 ? distance / (ONE / 8) + 1 : 1;
    if (steps > 256) {
        return;
    }

    const fixed step_x = dx / steps;
    const fixed step_y = dy / steps;

    for (int32_t step = 0; step < steps; ++step) {
        if (can_stand(map, *x + step_x, *y, radius)) {
            *x += step_x;
        }

        if (can_stand(map, *x, *y + step_y, radius)) {
            *y += step_y;
        }
    }
}
