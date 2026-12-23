#ifndef BOD_FONT_H
#define BOD_FONT_H

#include "canvas.h"

enum { FONT_HEIGHT = 7 };

void text_centered(struct canvas *canvas, int32_t center_x, int32_t y, const char *text,
                   uint32_t color, int32_t scale);
void value_centered(struct canvas *canvas, int32_t center_x, int32_t y, const char *label,
                    int32_t value, uint32_t color);

#endif
