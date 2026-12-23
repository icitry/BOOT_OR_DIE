#include "canvas.h"

#include <stdbool.h>
#include <stddef.h>

#include "fixed.h"

void clear_canvas(struct canvas *canvas, uint32_t color) {
    for (int32_t y = 0; y < canvas->height; ++y) {
        for (int32_t x = 0; x < canvas->width; ++x) {
            canvas->pixels[(size_t)y * (size_t)canvas->width + (size_t)x] = color;
        }
    }
}

void draw_pixel(struct canvas *canvas, int32_t x, int32_t y, uint32_t color) {
    if (x >= 0 && y >= 0 && x < canvas->width && y < canvas->height) {
        canvas->pixels[(size_t)y * (size_t)canvas->width + (size_t)x] = color;
    }
}

void blend_pixel(struct canvas *canvas, int32_t x, int32_t y, uint32_t color, uint32_t alpha) {
    if (!alpha || x < 0 || y < 0 || x >= canvas->width || y >= canvas->height) {
        return;
    }

    uint32_t *pixel = &canvas->pixels[(size_t)y * (size_t)canvas->width + (size_t)x];
    if (alpha >= 255) {
        *pixel = color;
        return;
    }

    uint32_t background = *pixel, inverse = 255 - alpha;

    uint32_t red = (((color >> 16) & 255) * alpha + ((background >> 16) & 255) * inverse) / 255;
    uint32_t green = (((color >> 8) & 255) * alpha + ((background >> 8) & 255) * inverse) / 255;
    uint32_t blue = ((color & 255) * alpha + (background & 255) * inverse) / 255;

    *pixel = (red << 16) | (green << 8) | blue;
}

void fill_rect(struct canvas *canvas, int32_t x, int32_t y, int32_t width, int32_t height,
               uint32_t color) {
    int64_t right = (int64_t)x + width, bottom = (int64_t)y + height;
    if (width <= 0 || height <= 0 || right <= 0 || bottom <= 0) {
        return;
    }

    if (x < 0) {
        x = 0;
    }

    if (y < 0) {
        y = 0;
    }

    if (right > canvas->width) {
        right = canvas->width;
    }

    if (bottom > canvas->height) {
        bottom = canvas->height;
    }

    for (int32_t row = y; row < bottom; ++row) {
        for (int32_t column = x; column < right; ++column) {
            canvas->pixels[(size_t)row * (size_t)canvas->width + (size_t)column] = color;
        }
    }
}

enum { CLIP_LEFT = 1, CLIP_RIGHT = 2, CLIP_TOP = 4, CLIP_BOTTOM = 8 };

struct point {
    int32_t x, y;
};

static int32_t clip_flags(const struct canvas *canvas, struct point point) {
    return (point.x < 0 ? CLIP_LEFT : 0) | (point.x >= canvas->width ? CLIP_RIGHT : 0) |
           (point.y < 0 ? CLIP_TOP : 0) | (point.y >= canvas->height ? CLIP_BOTTOM : 0);
}

static int32_t interpolate_edge(int32_t from, int32_t to, int64_t numerator, int64_t denominator) {
    int64_t delta = (int64_t)to - from;

    // The product of two 32-bit coordinate differences can exceed INT64_MAX.
    bool negative = (delta < 0) ^ (numerator < 0) ^ (denominator < 0);
    uint64_t product =
        (uint64_t)(delta < 0 ? -delta : delta) * (uint64_t)(numerator < 0 ? -numerator : numerator);
    uint64_t divisor = (uint64_t)(denominator < 0 ? -denominator : denominator);
    int64_t offset = (int64_t)(product / divisor);
    return (int32_t)((int64_t)from + (negative ? -offset : offset));
}

static bool clip_line(const struct canvas *canvas, struct point *start, struct point *end) {
    for (int32_t pass = 0; pass < 8; ++pass) {
        int32_t start_flags = clip_flags(canvas, *start), end_flags = clip_flags(canvas, *end);
        if (!(start_flags | end_flags)) {
            return true;
        }

        if (start_flags & end_flags) {
            return false;
        }

        int32_t outside = start_flags ? start_flags : end_flags;
        struct point clipped;
        if (outside & (CLIP_TOP | CLIP_BOTTOM)) {
            clipped.y = outside & CLIP_TOP ? 0 : canvas->height - 1;
            clipped.x = interpolate_edge(start->x, end->x, (int64_t)clipped.y - start->y,
                                         (int64_t)end->y - start->y);
        } else {
            clipped.x = outside & CLIP_LEFT ? 0 : canvas->width - 1;
            clipped.y = interpolate_edge(start->y, end->y, (int64_t)clipped.x - start->x,
                                         (int64_t)end->x - start->x);
        }

        if (start_flags) {
            *start = clipped;
        } else {
            *end = clipped;
        }
    }

    return false;
}

void draw_line(struct canvas *canvas, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
               uint32_t color) {
    struct point start = {.x = x0, .y = y0};
    struct point end = {.x = x1, .y = y1};
    if (canvas->width <= 0 || canvas->height <= 0 || !clip_line(canvas, &start, &end)) {
        return;
    }

    int32_t dx = fixed_abs(end.x - start.x), dy = -fixed_abs(end.y - start.y);
    int32_t step_x = start.x < end.x ? 1 : -1, step_y = start.y < end.y ? 1 : -1;
    int64_t error = (int64_t)dx + dy;

    for (;;) {
        draw_pixel(canvas, start.x, start.y, color);
        if (start.x == end.x && start.y == end.y) {
            break;
        }

        int64_t twice = error * 2;
        if (twice >= dy) {
            error += dy;
            start.x += step_x;
        }

        if (twice <= dx) {
            error += dx;
            start.y += step_y;
        }
    }
}

uint32_t shade(uint32_t color, int32_t light) {
    if (light < 0) {
        light = 0;
    }

    if (light > 256) {
        light = 256;
    }

    return (((((color >> 16) & 255) * (uint32_t)light) >> 8) << 16) |
           (((((color >> 8) & 255) * (uint32_t)light) >> 8) << 8) |
           (((color & 255) * (uint32_t)light) >> 8);
}
