#ifndef BOD_INTRO_H
#define BOD_INTRO_H

#include <stdint.h>

struct canvas;

enum { INTRO_DURATION_MS = 3400 };

uint32_t intro_frame_time(uint32_t elapsed_ms);
void render_intro(struct canvas *canvas, uint32_t elapsed_ms);

#endif
