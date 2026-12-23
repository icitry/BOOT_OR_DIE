#include "font.h"

#include <stddef.h>

enum { GLYPH_WIDTH = 5, GLYPH_STEP = GLYPH_WIDTH + 1 };

static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:.-/!?+<>%=";
static const uint8_t glyphs[][FONT_HEIGHT] = {
    {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {15, 16, 16, 16, 16, 16, 15},
    {30, 17, 17, 17, 17, 17, 30}, {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16},
    {15, 16, 16, 23, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17}, {31, 4, 4, 4, 4, 4, 31},
    {7, 2, 2, 2, 18, 18, 12},     {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
    {17, 27, 21, 21, 17, 17, 17}, {17, 25, 25, 21, 19, 19, 17}, {14, 17, 17, 17, 17, 17, 14},
    {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17},
    {15, 16, 16, 14, 1, 1, 30},   {31, 4, 4, 4, 4, 4, 4},       {17, 17, 17, 17, 17, 17, 14},
    {17, 17, 17, 17, 17, 10, 4},  {17, 17, 17, 21, 21, 27, 17}, {17, 17, 10, 4, 10, 17, 17},
    {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31},     {14, 17, 19, 21, 25, 17, 14},
    {4, 12, 4, 4, 4, 4, 14},      {14, 17, 1, 6, 8, 16, 31},    {30, 1, 1, 14, 1, 1, 30},
    {2, 6, 10, 18, 31, 2, 2},     {31, 16, 16, 30, 1, 1, 30},   {14, 16, 16, 30, 17, 17, 14},
    {31, 1, 2, 4, 8, 8, 8},       {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14},
    {0, 4, 4, 0, 4, 4, 0},        {0, 0, 0, 0, 0, 6, 6},        {0, 0, 0, 31, 0, 0, 0},
    {1, 2, 2, 4, 8, 8, 16},       {4, 4, 4, 4, 4, 0, 4},        {14, 17, 1, 2, 4, 0, 4},
    {0, 4, 4, 31, 4, 4, 0},       {2, 4, 8, 16, 8, 4, 2},       {8, 4, 2, 1, 2, 4, 8},
    {17, 2, 4, 4, 8, 16, 17},     {0, 0, 31, 0, 31, 0, 0}};

_Static_assert(sizeof(alphabet) - 1 == sizeof(glyphs) / sizeof(*glyphs),
               "Each font character needs a glyph");

static const uint8_t *find_glyph(char character) {
    if (character >= 'a' && character <= 'z') {
        character = (char)(character - 'a' + 'A');
    }

    for (size_t index = 0; alphabet[index]; ++index) {
        if (alphabet[index] == character) {
            return glyphs[index];
        }
    }

    return NULL;
}

static void draw_text(struct canvas *canvas, int64_t x, int32_t y, const char *text, uint32_t color,
                      int32_t scale) {
    if (y >= canvas->height || (int64_t)y + FONT_HEIGHT * scale <= 0) {
        return;
    }

    for (; *text && x < canvas->width; ++text, x += GLYPH_STEP * scale) {
        const uint8_t *glyph = find_glyph(*text);
        if (!glyph || x + GLYPH_WIDTH * scale <= 0) {
            continue;
        }

        for (int32_t row = 0; row < FONT_HEIGHT; ++row) {
            for (int32_t col = 0; col < GLYPH_WIDTH; ++col) {
                int64_t draw_x = x + col * scale;
                int64_t draw_y = (int64_t)y + row * scale;
                if (draw_x < canvas->width && draw_y < canvas->height &&
                    (glyph[row] & (1u << (GLYPH_WIDTH - 1 - col)))) {
                    fill_rect(canvas, (int32_t)draw_x, (int32_t)draw_y, scale, scale, color);
                }
            }
        }
    }
}

void text_centered(struct canvas *canvas, int32_t center_x, int32_t y, const char *text,
                   uint32_t color, int32_t scale) {
    if (scale < 1 || scale > 8) {
        return;
    }

    // Center on the visible pixels so spaces and narrow outer glyphs do not shift the title.
    int64_t first_pixel = -1, end_pixel = 0, offset = 0;
    for (const char *character = text; *character; ++character, offset += GLYPH_STEP) {
        if (offset > INT32_MAX) {
            return;
        }

        const uint8_t *glyph = find_glyph(*character);
        if (!glyph) {
            continue;
        }

        uint8_t columns = 0;

        for (int32_t row = 0; row < FONT_HEIGHT; ++row) {
            columns |= glyph[row];
        }

        for (int32_t col = 0; col < GLYPH_WIDTH; ++col) {
            if (columns & (1u << (GLYPH_WIDTH - 1 - col))) {
                if (first_pixel < 0) {
                    first_pixel = offset + col;
                }

                end_pixel = offset + col + 1;
            }
        }
    }

    if (first_pixel >= 0) {
        int64_t ink_center = (first_pixel + end_pixel) * scale / 2;
        draw_text(canvas, center_x - ink_center, y, text, color, scale);
    }
}

void value_centered(struct canvas *canvas, int32_t center_x, int32_t y, const char *label,
                    int32_t value, uint32_t color) {
    char text[32];
    char *start = text + sizeof(text) - 1;
    uint32_t magnitude = value < 0 ? (uint32_t)(-(int64_t)value) : (uint32_t)value;
    *start = 0;

    do {
        *--start = (char)('0' + magnitude % 10);
        magnitude /= 10;
    } while (magnitude);

    if (value < 0) {
        *--start = '-';
    }

    size_t capacity = (size_t)(start - text) - 1;
    size_t length = 0;
    while (length < capacity && label[length]) {
        ++length;
    }

    if (label[length]) {
        return;
    }

    *--start = ' ';
    while (length > 0) {
        *--start = label[--length];
    }

    text_centered(canvas, center_x, y, start, color, 1);
}
