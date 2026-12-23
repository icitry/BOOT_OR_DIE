#include "map.h"

#include <stddef.h>

enum tile_kind tile_at(const struct map *map, int32_t x, int32_t y) {
    if (x < 0 || y < 0 || x >= MAP_W || y >= MAP_H) {
        return WALL;
    }

    return (enum tile_kind)map->tiles[y * MAP_W + x];
}

int32_t cell_at(fixed x, fixed y) {
    if (x < 0 || y < 0 || x >= MAP_W * ONE || y >= MAP_H * ONE) {
        return -1;
    }

    return y / ONE * MAP_W + x / ONE;
}

static int32_t neighbor(int32_t cell, int32_t direction) {
    static const int32_t offsets[] = {-1, 1, -MAP_W, MAP_W};
    int32_t next = cell + offsets[direction];
    if (next < 0 || next >= MAP_CELLS || (direction < 2 && cell / MAP_W != next / MAP_W)) {
        return -1;
    }

    return next;
}

static bool can_visit(const struct map *map, int32_t cell, bool pass_doors) {
    return map->tiles[cell] == FLOOR || (pass_doors && map->tiles[cell] == DOOR);
}

void map_distances(const struct map *map, int32_t start, bool pass_doors,
                   uint16_t distances[MAP_CELLS]) {
    uint16_t queue[MAP_CELLS];
    size_t head = 0;
    size_t tail = 0;

    for (int32_t cell = 0; cell < MAP_CELLS; ++cell) {
        distances[cell] = NO_PATH;
    }

    if (start < 0 || start >= MAP_CELLS || !can_visit(map, start, pass_doors)) {
        return;
    }

    queue[tail++] = (uint16_t)start;
    distances[start] = 0;

    while (head < tail) {
        int32_t cell = queue[head++];

        for (int32_t direction = 0; direction < 4; ++direction) {
            int32_t next = neighbor(cell, direction);
            if (next >= 0 && distances[next] == NO_PATH && can_visit(map, next, pass_doors)) {
                distances[next] = (uint16_t)(distances[cell] + 1);

                // Marking on discovery enqueues each cell at most once.
                queue[tail++] = (uint16_t)next;
            }
        }
    }
}

int32_t closer_cell(const uint16_t distances[MAP_CELLS], int32_t cell) {
    if (cell < 0 || cell >= MAP_CELLS) {
        return cell;
    }

    int32_t best = cell;

    for (int32_t direction = 0; direction < 4; ++direction) {
        int32_t next = neighbor(cell, direction);
        if (next >= 0 && distances[next] < distances[best]) {
            best = next;
        }
    }

    return best;
}
