#ifndef BOD_GAME_H
#define BOD_GAME_H

#include "input.h"
#include "map.h"

enum { MAX_ENEMIES = 8, MAX_PROJECTILES = 32, MAX_PICKUPS = 24 };

enum game_state { TITLE, PLAYING, DEAD, VICTORY };

enum game_action { GAME_ERROR = -1, CONTINUE_GAME = 0, START_WINDOWS };

enum enemy_kind { ENEMY_MEDIUM, ENEMY_WEAK, ENEMY_BOSS };

enum projectile_kind { GUARD_BOLT, BOSS_BOLT };

enum pickup_kind { PICK_HEALTH, PICK_AMMO };

struct player {
    fixed x, y;
    int32_t angle, health, ammo;
    int32_t move_ticks, move_sign, fire_cooldown;
};

struct enemy {
    fixed x, y;
    fixed dash_x, dash_y;
    enum enemy_kind kind;
    int32_t hp, max_hp, phase;
    int32_t flash, cooldown, melee_cooldown, windup, shots, dash_ticks;
    bool awake;
};

struct projectile {
    fixed x, y, dx, dy, source_x, source_y;
    int32_t life, damage;
    enum projectile_kind kind;
};

struct pickup {
    fixed x, y;
    enum pickup_kind kind;
    int32_t amount;
    bool active;
};

struct hud {
    int32_t recoil, hit_flash, damage_flash, damage_angle;
    int32_t pickup_flash, empty_flash, shield_flash;
    enum pickup_kind pickup_kind;
    int32_t help_debounce, map_debounce;
    bool help_visible, map_visible;
};

struct game {
    struct map map;
    struct player player;
    struct enemy enemies[MAX_ENEMIES];
    struct projectile projectiles[MAX_PROJECTILES];
    struct pickup pickups[MAX_PICKUPS];
    uint16_t navigation[MAP_CELLS];
    int32_t enemy_count, victory_ticks;
    bool boss_awake;
    uint32_t ticks, seed, rng;
    enum game_state state;
    struct hud hud;
};

bool game_init(struct game *game, uint32_t seed);
enum game_action game_tick(struct game *game, input_bits input);

int32_t guards_alive(const struct game *game);
const struct enemy *find_boss(const struct game *game);

#endif
