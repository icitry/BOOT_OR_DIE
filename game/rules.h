#ifndef BOD_RULES_H
#define BOD_RULES_H

#include "game.h"

enum { MAX_HEALTH = 100, MAX_AMMO = 99 };

uint32_t next_random(struct game *game);
void move_player(struct game *game, input_bits input);
void hurt_player(struct game *game, int32_t damage, fixed source_x, fixed source_y);
bool open_door(struct game *game);
void fire_weapon(struct game *game);

void update_navigation(struct game *game);
void update_enemies(struct game *game);
void update_boss(struct game *game);
void spawn_bolt(struct game *game, const struct enemy *enemy, int32_t angle);
void update_bolts(struct game *game);

void add_pickup(struct game *game, fixed x, fixed y, enum pickup_kind kind, int32_t amount);
void collect_pickups(struct game *game);

#endif
