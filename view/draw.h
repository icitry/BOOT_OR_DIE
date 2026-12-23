#ifndef BOD_DRAW_H
#define BOD_DRAW_H

#include "../engine/font.h"
#include "../game/game.h"
#include "view.h"

enum { VIEW_H = 184, CAMERA_PLANE = 43254 };

void render_world(const struct game *game, struct canvas *canvas, fixed depth[BOD_W]);
void render_sprites(const struct game *game, struct canvas *canvas, const fixed depth[BOD_W]);

void draw_status_bar(const struct game *game, struct canvas *canvas);
void draw_minimap(const struct game *game, struct canvas *canvas);
void draw_boss_bar(const struct enemy *boss, struct canvas *canvas);
void draw_reticle(const struct game *game, struct canvas *canvas);
void draw_weapon(const struct game *game, struct canvas *canvas);
void draw_damage(const struct game *game, struct canvas *canvas);
void draw_notices(const struct game *game, struct canvas *canvas);
void draw_menu(const struct game *game, struct canvas *canvas);

#endif
