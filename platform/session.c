#include "session.h"
#include "../engine/canvas.h"
#include "../view/intro.h"
#include "../view/view.h"
#include "clock.h"
#include "console.h"
#include "display.h"
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiLib.h>

struct frame_time {
    UINT64 last_us, carry_us;
    input_bits pending;
};

struct frame_stats {
    UINT64 frames, render_us, present_us;
};

static EFI_STATUS animate_intro(const struct clock *clock, const struct display *display,
                                struct canvas *canvas, enum game_action *action) {
    UINT64 started_at = clock_us(clock);
    UINT32 last_frame = MAX_UINT32;

    for (;;) {
        input_bits pressed;
        EFI_STATUS status = poll_input(&pressed);
        if (EFI_ERROR(status)) {
            return status;
        }

        if (pressed & IN_ESCAPE) {
            *action = START_WINDOWS;
            return EFI_SUCCESS;
        }

        UINT64 elapsed_us = clock_us(clock) - started_at;
        UINT64 elapsed_ms = elapsed_us / 1000;
        if (elapsed_ms >= INTRO_DURATION_MS) {
            return EFI_SUCCESS;
        }

        UINT64 frame_us = elapsed_us / INTRO_FRAME_US * INTRO_FRAME_US;
        UINT32 frame = intro_frame_time((uint32_t)(frame_us / 1000));
        if (frame != last_frame) {
            render_intro(canvas, frame);
            status = present_native(display, canvas);
            if (EFI_ERROR(status)) {
                return status;
            }

            last_frame = frame;
        }

        status = wait_input(clock->tick);
        if (EFI_ERROR(status)) {
            return status;
        }
    }
}

static EFI_STATUS show_intro(const struct clock *clock, const struct display *display,
                             enum game_action *action) {
    struct canvas canvas = {
        .width = (int32_t)display->width / 2,
        .height = (int32_t)display->height / 2,
    };
    UINTN count = (UINTN)canvas.width * (UINTN)canvas.height;
    canvas.pixels = AllocatePool(count * sizeof(*canvas.pixels));
    if (!canvas.pixels) {
        return EFI_SUCCESS;
    }

    EFI_STATUS status = animate_intro(clock, display, &canvas, action);
    FreePool(canvas.pixels);
    return status;
}

static void accumulate(struct frame_time *time, UINT64 now_us, input_bits pressed) {
    const UINT64 catchup_us = FRAME_US * 5;
    time->pending |= pressed;

    UINT64 elapsed_us = now_us - time->last_us;
    UINT64 room_us = catchup_us - time->carry_us;
    time->carry_us += elapsed_us < room_us ? elapsed_us : room_us;
    time->last_us = now_us;
}

static enum game_action advance(struct game *game, struct frame_time *time) {
    while (time->carry_us >= FRAME_US) {
        enum game_action action = game_tick(game, time->pending);
        time->pending = 0;
        time->carry_us -= FRAME_US;
        if (action != CONTINUE_GAME) {
            return action;
        }
    }

    return CONTINUE_GAME;
}

static EFI_STATUS draw_frame(const struct game *game, const struct clock *clock,
                             const struct display *display, struct canvas *canvas,
                             struct frame_stats *stats) {
    UINT64 render_start = clock_us(clock);
    render_game(game, canvas);

    UINT64 present_start = clock_us(clock);
    EFI_STATUS status = present(display, canvas);

    stats->render_us += present_start - render_start;
    stats->present_us += clock_us(clock) - present_start;
    ++stats->frames;
    return status;
}

static EFI_STATUS play(struct game *game, const struct clock *clock, const struct display *display,
                       struct canvas *canvas, enum game_action *action, struct frame_stats *stats) {
    struct frame_time time = {.last_us = clock_us(clock)};
    EFI_STATUS status;

    for (;;) {
        input_bits pressed;
        status = poll_input(&pressed);
        if (EFI_ERROR(status)) {
            break;
        }

        if (pressed & IN_ESCAPE) {
            *action = game_tick(game, pressed);
            break;
        }

        accumulate(&time, clock_us(clock), pressed);
        if (time.carry_us < FRAME_US) {
            status = wait_input(clock->tick);
        } else {
            *action = advance(game, &time);
            if (*action != CONTINUE_GAME) {
                break;
            }

            status = draw_frame(game, clock, display, canvas, stats);
        }

        if (EFI_ERROR(status)) {
            break;
        }
    }

    if (EFI_ERROR(status)) {
        return status;
    }

    return *action == GAME_ERROR ? EFI_COMPROMISED_DATA : EFI_SUCCESS;
}

EFI_STATUS run_game(uint32_t seed, enum game_action *action) {
    static struct game game;
    static uint32_t pixels[BOD_W * BOD_H];
    struct canvas canvas = {.pixels = pixels, .width = BOD_W, .height = BOD_H};
    struct display display = {.gop = NULL};
    struct clock clock = {.tick = NULL};
    struct frame_stats stats = {.frames = 0};
    UINT64 elapsed_us = 0;
    EFI_STATUS clock_status, display_status;

    *action = CONTINUE_GAME;
    if (!game_init(&game, seed)) {
        return EFI_COMPROMISED_DATA;
    }

    EFI_STATUS status = open_display(&display, &canvas);
    if (EFI_ERROR(status)) {
        goto cleanup;
    }

    status = open_clock(&clock, INTRO_FRAME_US);
    if (EFI_ERROR(status)) {
        goto cleanup;
    }

    status = show_intro(&clock, &display, action);
    if (EFI_ERROR(status) || *action != CONTINUE_GAME) {
        goto cleanup;
    }

    status = set_clock_period(&clock, FRAME_US);
    if (EFI_ERROR(status)) {
        goto cleanup;
    }

    UINT64 play_started_at = clock_us(&clock);
    status = play(&game, &clock, &display, &canvas, action, &stats);
    elapsed_us = clock_us(&clock) - play_started_at;

cleanup:
    clock_status = close_clock(&clock);
    display_status = close_display(&display);
    if (EFI_ERROR(clock_status)) {
        Print(L"Clock cleanup failed: %r\r\n", clock_status);
        if (!EFI_ERROR(status)) {
            status = clock_status;
        }
    }

    if (EFI_ERROR(display_status)) {
        Print(L"Display cleanup failed: %r\r\n", display_status);
        if (!EFI_ERROR(status)) {
            status = display_status;
        }
    }

    if (elapsed_us) {
        Print(L"Frames=%lu elapsed_us=%lu render_us=%lu transfer_us=%lu\r\n", stats.frames,
              elapsed_us, stats.render_us, stats.present_us);
    }

    return status;
}
