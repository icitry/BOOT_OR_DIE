#ifndef BOD_MAP_H
#define BOD_MAP_H

#include <stdbool.h>

#include "../engine/fixed.h"

enum { MAP_W = 32, MAP_H = 24, MAP_CELLS = MAP_W * MAP_H, NO_PATH = 65535 };

enum tile_kind { FLOOR, WALL, COVER, DOOR };

struct map {
    uint8_t tiles[MAP_CELLS];
};

struct ray_hit {
    fixed distance;
    int32_t side, tex_x, map_x, map_y;
    enum tile_kind tile;
};

enum tile_kind tile_at(const struct map *map, int32_t x, int32_t y);
int32_t cell_at(fixed x, fixed y);
void map_distances(const struct map *map, int32_t start, bool pass_doors,
                   uint16_t distances[MAP_CELLS]);
int32_t closer_cell(const uint16_t distances[MAP_CELLS], int32_t cell);

bool can_stand(const struct map *map, fixed x, fixed y, fixed radius);
void slide(const struct map *map, fixed *x, fixed *y, fixed dx, fixed dy, fixed radius);
struct ray_hit cast_ray(const struct map *map, fixed x, fixed y, fixed dx, fixed dy);
bool has_sight(const struct map *map, fixed x0, fixed y0, fixed x1, fixed y1);

#endif
