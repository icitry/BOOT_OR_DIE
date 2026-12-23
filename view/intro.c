#include "intro.h"

#include <stddef.h>

#include "../engine/canvas.h"
#include "../engine/fixed.h"
#include "../generated/win_logo_pixels.h"

enum { FREEZE_AT_MS = 1600, TEAR_AT_MS = 2450, BLACK_AT_MS = 2900, TEAR_FRAME_MS = 30 };
enum { PIXEL_UNIT = 256 };

static uint32_t mix_color(uint32_t from, uint32_t to, uint32_t weight) {
    uint32_t inverse = PIXEL_UNIT - weight;
    uint32_t red = ((from >> 16) * inverse + (to >> 16) * weight) / PIXEL_UNIT;
    uint32_t green = (((from >> 8) & 255) * inverse + ((to >> 8) & 255) * weight) / PIXEL_UNIT;
    uint32_t blue = ((from & 255) * inverse + (to & 255) * weight) / PIXEL_UNIT;
    return (red << 16) | (green << 8) | blue;
}

static int32_t sample_position(int32_t pixel, int32_t extent, int32_t source_extent) {
    // Sample at pixel centers to keep the image aligned when it is resized.
    int32_t sample = (pixel * PIXEL_UNIT + PIXEL_UNIT / 2) * source_extent / extent - PIXEL_UNIT / 2;
    int32_t last = (source_extent - 1) * PIXEL_UNIT;
    if (sample < 0) {
        return 0;
    }

    return sample > last ? last : sample;
}

static void draw_boot_logo(struct canvas *canvas) {
    int32_t height = canvas->height / 3;
    int32_t width = height * WIN_LOGO_WIDTH / WIN_LOGO_HEIGHT;
    if (width > canvas->width / 2) {
        width = canvas->width / 2;
        height = width * WIN_LOGO_HEIGHT / WIN_LOGO_WIDTH;
    }

    if (width < 2 || height < 2) {
        return;
    }

    int32_t left = (canvas->width - width) / 2;
    int32_t top = canvas->height * 37 / 100 - height / 2;

    for (int32_t y = 0; y < height; ++y) {
        int32_t source_y = sample_position(y, height, WIN_LOGO_HEIGHT);
        int32_t row = source_y / PIXEL_UNIT;
        int32_t below = row < WIN_LOGO_HEIGHT - 1 ? row + 1 : row;
        uint32_t y_weight = (uint32_t)(source_y % PIXEL_UNIT);

        for (int32_t x = 0; x < width; ++x) {
            int32_t source_x = sample_position(x, width, WIN_LOGO_WIDTH);
            int32_t column = source_x / PIXEL_UNIT;
            int32_t right = column < WIN_LOGO_WIDTH - 1 ? column + 1 : column;
            uint32_t x_weight = (uint32_t)(source_x % PIXEL_UNIT);

            uint32_t upper = mix_color(win_logo_pixels[row * WIN_LOGO_WIDTH + column],
                                       win_logo_pixels[row * WIN_LOGO_WIDTH + right], x_weight);
            uint32_t lower = mix_color(win_logo_pixels[below * WIN_LOGO_WIDTH + column],
                                       win_logo_pixels[below * WIN_LOGO_WIDTH + right], x_weight);
            draw_pixel(canvas, left + x, top + y, mix_color(upper, lower, y_weight));
        }
    }
}

static void draw_dot(struct canvas *canvas, int32_t center_x, int32_t center_y, int32_t radius,
                     uint32_t color) {
    const int32_t sample_step = PIXEL_UNIT / 4;
    const int32_t radius_sq = radius * radius;

    for (int32_t y = (center_y - radius) / PIXEL_UNIT; y <= (center_y + radius) / PIXEL_UNIT; ++y) {
        for (int32_t x = (center_x - radius) / PIXEL_UNIT; x <= (center_x + radius) / PIXEL_UNIT; ++x) {
            uint32_t coverage = 0;
            // Sample inside each pixel so circles stay smooth between pixel centers.
            for (int32_t sy = sample_step / 2; sy < PIXEL_UNIT; sy += sample_step) {
                for (int32_t sx = sample_step / 2; sx < PIXEL_UNIT; sx += sample_step) {
                    int32_t dx = x * PIXEL_UNIT + sx - center_x;
                    int32_t dy = y * PIXEL_UNIT + sy - center_y;
                    coverage += dx * dx + dy * dy <= radius_sq;
                }
            }

            blend_pixel(canvas, x, y, color, coverage * 255 / 16);
        }
    }
}

static void draw_spinner(struct canvas *canvas, uint32_t elapsed_ms) {
    enum { LAP_MS = 900, DOT_GAP = 23 };
    static const uint32_t trail[] = {0xe9edf2, 0xb9c0c9, 0x818994, 0x535b65, 0x272d34};
    int32_t orbit = canvas->height * PIXEL_UNIT / 20;
    int32_t radius = canvas->height * PIXEL_UNIT / 175;
    int32_t x = canvas->width * PIXEL_UNIT / 2;
    int32_t y = canvas->height * PIXEL_UNIT * 4 / 5;
    int32_t angle = (int32_t)(elapsed_ms % LAP_MS * TURN / LAP_MS) - TURN / 4;

    for (size_t dot = 0; dot < sizeof trail / sizeof trail[0]; ++dot, angle -= DOT_GAP) {
        int32_t dx = fixed_mul(orbit, fixed_cos(angle));
        int32_t dy = fixed_mul(orbit, fixed_sin(angle));
        draw_dot(canvas, x + dx, y + dy, radius, trail[dot]);
    }
}

static void shift_row(uint32_t *row, int32_t width, int32_t shift) {
    // Read each source pixel before its slot can be overwritten by the shifted row.
    int32_t x = shift > 0 ? width - 1 : 0;
    int32_t step = shift > 0 ? -1 : 1;

    for (; x >= 0 && x < width; x += step) {
        int64_t source = (int64_t)x - shift;
        row[x] = source >= 0 && source < width ? row[source] : 0;
    }
}

static void tear_picture(struct canvas *canvas, int32_t frame) {
    int32_t band_height = 1 + canvas->height / 55;

    for (int32_t y = canvas->height / 8; y < canvas->height * 9 / 10; ++y) {
        int32_t band = y / band_height;
        if (frame >= (band * 11) % 17) {
            fill_rect(canvas, 0, y, canvas->width, 1, 0);
            continue;
        }

        int32_t drift = (frame + 1) * band_height * (3 + band % 11) / 3;
        uint32_t *row = &canvas->pixels[(size_t)y * (size_t)canvas->width];
        shift_row(row, canvas->width, band % 2 == 0 ? drift : -drift);
    }

    int32_t y = canvas->height / 3 + frame * 23 % (1 + canvas->height / 3);
    int32_t x = canvas->width / 2 - canvas->height / 3 + frame * 19 % (1 + canvas->height / 4);
    int32_t thickness = 1 + canvas->height / 200;
    fill_rect(canvas, x, y, canvas->height / 5 + frame * 7, thickness, 0x294e69);
    fill_rect(canvas, x + canvas->height / 9, y + thickness * 2, canvas->height / 10 + frame * 4,
              thickness, 0x422735);
}

uint32_t intro_frame_time(uint32_t elapsed_ms) {
    if (elapsed_ms >= BLACK_AT_MS) {
        return BLACK_AT_MS;
    }

    if (elapsed_ms >= TEAR_AT_MS) {
        return elapsed_ms - (elapsed_ms - TEAR_AT_MS) % TEAR_FRAME_MS;
    }

    return elapsed_ms < FREEZE_AT_MS ? elapsed_ms : FREEZE_AT_MS;
}

void render_intro(struct canvas *canvas, uint32_t elapsed_ms) {
    clear_canvas(canvas, 0);
    if (elapsed_ms >= BLACK_AT_MS) {
        return;
    }

    uint32_t spinner_ms = elapsed_ms < FREEZE_AT_MS ? elapsed_ms : FREEZE_AT_MS - 1;
    draw_boot_logo(canvas);
    draw_spinner(canvas, spinner_ms);

    if (elapsed_ms >= TEAR_AT_MS) {
        tear_picture(canvas, (int32_t)((elapsed_ms - TEAR_AT_MS) / TEAR_FRAME_MS));
    }
}
