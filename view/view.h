#ifndef BOD_VIEW_H
#define BOD_VIEW_H

struct canvas;
struct game;

enum { BOD_W = 320, BOD_H = 200 };

void render_game(const struct game *game, struct canvas *canvas);

#endif
