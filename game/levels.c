#include "rules.h"

enum { ROOM_COUNT = 6, ROOM_COLUMNS = 3 };

struct room {
    int32_t x, y;
};

struct corridor {
    int32_t start, end, lane;
    bool vertical;
};

static const int32_t routes[][ROOM_COUNT] = {
    {0, 1, 2, 5, 4, 3},
    {0, 3, 4, 1, 2, 5},
};

uint32_t next_random(struct game *game) {
    // Xorshift32 keeps procedural layouts reproducible for a given seed.
    uint32_t bits = game->rng;

    bits ^= bits << 13;
    bits ^= bits >> 17;
    bits ^= bits << 5;
    game->rng = bits;
    return bits;
}

static fixed tile_center(int32_t tile) {
    return tile * ONE + ONE / 2;
}

static void carve(struct map *map, int32_t x, int32_t y) {
    if (x > 0 && y > 0 && x < MAP_W - 1 && y < MAP_H - 1) {
        map->tiles[y * MAP_W + x] = FLOOR;
    }
}

static void carve_horizontal(struct map *map, int32_t from, int32_t to, int32_t y) {
    int32_t left = from < to ? from : to;
    int32_t right = from > to ? from : to;

    for (int32_t x = left; x <= right; ++x) {
        carve(map, x, y);
        carve(map, x, y + 1);
    }
}

static void carve_vertical(struct map *map, int32_t from, int32_t to, int32_t x) {
    int32_t top = from < to ? from : to;
    int32_t bottom = from > to ? from : to;

    for (int32_t y = top; y <= bottom; ++y) {
        carve(map, x, y);
        carve(map, x + 1, y);
    }
}

static struct room carve_room(struct game *game, int32_t index) {
    struct map *map = &game->map;
    int32_t half_width = 3 + next_random(game) % 2;
    const int32_t half_height = 3;
    const int32_t offset_x = (int32_t)(next_random(game) % 3) - 1;
    const int32_t offset_y = (int32_t)(next_random(game) % 3) - 1;
    const struct room room = {
        .x = 5 + index % ROOM_COLUMNS * 10 + offset_x,
        .y = 5 + index / ROOM_COLUMNS * 12 + offset_y,
    };

    for (int32_t y = room.y - half_height; y <= room.y + half_height; ++y) {
        for (int32_t x = room.x - half_width; x <= room.x + half_width; ++x) {
            carve(map, x, y);
        }
    }

    if (index != 0) {
        map->tiles[(room.y - 2) * MAP_W + room.x + 2] = COVER;
        if (next_random(game) & 1u) {
            map->tiles[(room.y + 2) * MAP_W + room.x - 2] = COVER;
        }
    }

    return room;
}

static struct corridor connect_rooms(struct game *game, struct room from, struct room to,
                                     bool same_column) {
    struct map *map = &game->map;
    bool horizontal_first = next_random(game) & 1u;

    if (horizontal_first) {
        carve_horizontal(map, from.x, to.x, from.y);
        carve_vertical(map, from.y, to.y, to.x);
    } else {
        carve_vertical(map, from.y, to.y, from.x);
        carve_horizontal(map, from.x, to.x, to.y);
    }

    if (same_column) {
        return (struct corridor){
            .start = from.y < to.y ? from.y : to.y,
            .end = from.y > to.y ? from.y : to.y,
            .lane = horizontal_first ? to.x : from.x,
            .vertical = true,
        };
    }

    return (struct corridor){
        .start = from.x < to.x ? from.x : to.x,
        .end = from.x > to.x ? from.x : to.x,
        .lane = horizontal_first ? from.y : to.y,
    };
}

static enum tile_kind corridor_tile(const struct map *map, bool vertical, int32_t along,
                                     int32_t across) {
    return vertical ? tile_at(map, across, along) : tile_at(map, along, across);
}

static bool fits_door(const struct map *map, struct corridor corridor, int32_t position) {
    bool vertical = corridor.vertical;
    int32_t lane = corridor.lane;
    if (corridor_tile(map, vertical, position, lane - 1) != WALL ||
        corridor_tile(map, vertical, position, lane + 2) != WALL) {
        return false;
    }

    for (int32_t along = position - 1; along <= position + 1; ++along) {
        if (corridor_tile(map, vertical, along, lane) != FLOOR ||
            corridor_tile(map, vertical, along, lane + 1) != FLOOR) {
            return false;
        }
    }

    return true;
}

static void place_door(struct map *map, struct corridor corridor) {
    int32_t middle = (corridor.start + corridor.end) / 2;
    int32_t best = -1;
    int32_t best_distance = corridor.end - corridor.start;

    for (int32_t position = corridor.start + 1; position < corridor.end; ++position) {
        int32_t distance = position < middle ? middle - position : position - middle;
        if (distance < best_distance && fits_door(map, corridor, position)) {
            best = position;
            best_distance = distance;
        }
    }

    if (best < 0) {
        return;
    }

    int32_t x = corridor.vertical ? corridor.lane : best;
    int32_t y = corridor.vertical ? best : corridor.lane;
    int32_t cell = y * MAP_W + x;
    map->tiles[cell] = DOOR;
    map->tiles[cell + (corridor.vertical ? 1 : MAP_W)] = DOOR;
}

static void place_enemies(struct game *game, const struct room rooms[ROOM_COUNT],
                          const int32_t *route) {
    game->enemy_count = ROOM_COUNT - 1;

    for (int32_t index = 0; index < game->enemy_count; ++index) {
        struct enemy *enemy = &game->enemies[index];
        struct room room = rooms[route[index + 1]];
        enemy->x = tile_center(room.x);
        enemy->y = tile_center(room.y);

        enemy->kind =
            index == game->enemy_count - 1 ? ENEMY_BOSS : (index % 2 ? ENEMY_WEAK : ENEMY_MEDIUM);
        enemy->hp = enemy->max_hp =
            enemy->kind == ENEMY_BOSS ? 360 : (enemy->kind == ENEMY_WEAK ? 30 : 45);
        enemy->cooldown = 30;
    }
}

static void place_supplies(struct game *game, const struct room rooms[ROOM_COUNT],
                           struct room arena) {
    for (int32_t index = 0; index < ROOM_COUNT; ++index) {
        struct room room = rooms[index];
        add_pickup(game, tile_center(room.x + 1), tile_center(room.y), PICK_AMMO, 18);
        if (index > 0) {
            add_pickup(game, tile_center(room.x - 1), tile_center(room.y + 1), PICK_HEALTH, 30);
        }
    }

    add_pickup(game, tile_center(arena.x + 2), tile_center(arena.y + 2), PICK_HEALTH, 30);
    add_pickup(game, tile_center(arena.x - 2), tile_center(arena.y - 2), PICK_AMMO, 18);
}

static bool reachable_spawn(const struct map *map, const uint16_t distances[MAP_CELLS], fixed x,
                            fixed y, fixed radius) {
    int32_t cell = cell_at(x, y);
    return cell >= 0 && can_stand(map, x, y, radius) && distances[cell] != NO_PATH;
}

static bool level_valid(const struct game *game) {
    const struct map *map = &game->map;

    for (int32_t y = 0; y < MAP_H; ++y) {
        for (int32_t x = 0; x < MAP_W; ++x) {
            enum tile_kind tile = tile_at(map, x, y);
            bool at_edge = x == 0 || y == 0 || x == MAP_W - 1 || y == MAP_H - 1;
            if (tile > DOOR || (at_edge && (tile == FLOOR || tile == DOOR))) {
                return false;
            }
        }
    }

    uint16_t distances[MAP_CELLS];
    map_distances(map, cell_at(game->player.x, game->player.y), true, distances);
    if (!reachable_spawn(map, distances, game->player.x, game->player.y, ONE / 5)) {
        return false;
    }

    for (int32_t i = 0; i < game->enemy_count; ++i) {
        const struct enemy *enemy = &game->enemies[i];
        if (!reachable_spawn(map, distances, enemy->x, enemy->y, ONE / 5)) {
            return false;
        }
    }

    for (int32_t i = 0; i < MAX_PICKUPS; ++i) {
        const struct pickup *pickup = &game->pickups[i];
        if (pickup->active && !reachable_spawn(map, distances, pickup->x, pickup->y, ONE / 8)) {
            return false;
        }
    }

    return true;
}

bool game_init(struct game *game, uint32_t seed) {
    *game = (struct game){
        .seed = seed,
        .rng = seed ? seed : 0x9e3779b9u,
        .state = TITLE,
        .player = {.health = MAX_HEALTH, .ammo = 36, .move_sign = 1},
        .hud = {.map_visible = true},
    };
    for (int32_t cell = 0; cell < MAP_CELLS; ++cell) {
        game->map.tiles[cell] = WALL;
    }

    const int32_t *route = routes[next_random(game) % (sizeof(routes) / sizeof(routes[0]))];
    struct room rooms[ROOM_COUNT];

    for (int32_t index = 0; index < ROOM_COUNT; ++index) {
        rooms[index] = carve_room(game, index);
    }

    struct corridor corridors[ROOM_COUNT - 1];

    for (int32_t index = 0; index < ROOM_COUNT - 1; ++index) {
        int32_t from = route[index], to = route[index + 1];
        corridors[index] =
            connect_rooms(game, rooms[from], rooms[to], from % ROOM_COLUMNS == to % ROOM_COLUMNS);
    }

    // Fit doors after all corridors are carved so later joins cannot cut through their walls.
    for (int32_t index = 0; index < ROOM_COUNT - 1; ++index) {
        place_door(&game->map, corridors[index]);
    }

    const struct room start = rooms[route[0]];
    const struct room next = rooms[route[1]];
    game->player.x = tile_center(start.x);
    game->player.y = tile_center(start.y);

    const int32_t turn_step = 8;
    const int32_t heading = angle_to((next.x - start.x) * ONE, (next.y - start.y) * ONE);
    game->player.angle = heading / turn_step * turn_step;

    place_enemies(game, rooms, route);
    place_supplies(game, rooms, rooms[route[ROOM_COUNT - 1]]);

    update_navigation(game);

    return level_valid(game);
}
