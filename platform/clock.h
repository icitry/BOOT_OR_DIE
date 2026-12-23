#ifndef BOD_CLOCK_H
#define BOD_CLOCK_H

#include <stdint.h>

#include <Uefi.h>

enum { FRAME_US = 33333, INTRO_FRAME_US = 16667 };

struct clock {
    EFI_EVENT tick;
    UINT64 origin, ticks_per_us;
};

uint32_t boot_seed(void);

// Pass a zero-initialized clock and close it after every open attempt.
EFI_STATUS open_clock(struct clock *clock, UINT64 period_us);
EFI_STATUS set_clock_period(const struct clock *clock, UINT64 period_us);
UINT64 clock_us(const struct clock *clock);
EFI_STATUS close_clock(struct clock *clock);

#endif
