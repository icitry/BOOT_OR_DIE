#include "clock.h"
#include <Library/BaseLib.h>
#include <Library/UefiBootServicesTableLib.h>

uint32_t boot_seed(void) {
    UINT64 counter = AsmReadTsc();
    return (uint32_t)counter ^ (uint32_t)(counter >> 32);
}

EFI_STATUS set_clock_period(const struct clock *clock, UINT64 period_us) {
    return gBS->SetTimer(clock->tick, TimerPeriodic, period_us * 10);
}

EFI_STATUS open_clock(struct clock *clock, UINT64 period_us) {
    const UINTN calibration_us = 20000;
    UINT64 start = AsmReadTsc();
    EFI_STATUS status = gBS->Stall(calibration_us);
    if (EFI_ERROR(status)) {
        return status;
    }

    clock->origin = AsmReadTsc();
    clock->ticks_per_us = (clock->origin - start) / calibration_us;
    if (!clock->ticks_per_us) {
        return EFI_UNSUPPORTED;
    }

    EFI_EVENT tick;
    status = gBS->CreateEvent(EVT_TIMER, 0, NULL, NULL, &tick);
    if (EFI_ERROR(status)) {
        return status;
    }

    clock->tick = tick;

    return set_clock_period(clock, period_us);
}

UINT64 clock_us(const struct clock *clock) {
    return DivU64x64Remainder(AsmReadTsc() - clock->origin, clock->ticks_per_us, NULL);
}

EFI_STATUS close_clock(struct clock *clock) {
    if (!clock->tick) {
        return EFI_SUCCESS;
    }

    // Closing a timer event also removes it from the firmware timer queue.
    EFI_STATUS status = gBS->CloseEvent(clock->tick);
    if (!EFI_ERROR(status)) {
        clock->tick = NULL;
    }

    return status;
}
