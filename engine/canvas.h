#ifndef BOD_CANVAS_H
#define BOD_CANVAS_H

#include <stdint.h>

struct canvas {
    // The caller owns width * height pixels in row-major order.
    uint32_t *pixels;
    int32_t width, height;
};

void clear_canvas(struct canvas *canvas, uint32_t color);
void draw_pixel(struct canvas *canvas, int32_t x, int32_t y, uint32_t color);
void blend_pixel(struct canvas *canvas, int32_t x, int32_t y, uint32_t color, uint32_t alpha);
void fill_rect(struct canvas *canvas, int32_t x, int32_t y, int32_t width, int32_t height,
               uint32_t color);
void draw_line(struct canvas *canvas, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
               uint32_t color);
uint32_t shade(uint32_t color, int32_t light);

#endif
