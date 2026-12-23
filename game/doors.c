#include "rules.h"

static void clear_door(struct map *map, int32_t x, int32_t y) {
    if (tile_at(map, x, y) == DOOR) {
        map->tiles[y * MAP_W + x] = FLOOR;
    }
}

bool open_door(struct game *game) {
    struct map *map = &game->map;
    const struct player *player = &game->player;
    struct ray_hit hit = cast_ray(map, player->x, player->y, fixed_cos(player->angle),
                                  fixed_sin(player->angle));
    if (hit.tile != DOOR || hit.distance > ONE * 3 / 2) {
        return false;
    }

    if (hit.map_x <= 0 || hit.map_y <= 0 || hit.map_x >= MAP_W - 1 || hit.map_y >= MAP_H - 1) {
        return false;
    }

    int32_t x = hit.map_x, y = hit.map_y;
    clear_door(map, x, y);
    clear_door(map, x - 1, y);
    clear_door(map, x + 1, y);
    clear_door(map, x, y - 1);
    clear_door(map, x, y + 1);
    return true;
}
