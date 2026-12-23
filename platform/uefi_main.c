#include "boot.h"
#include "clock.h"
#include "session.h"
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>

// The firmware ABI requires EFI_STATUS and EFIAPI at the entry point.
EFI_STATUS EFIAPI uefi_main(EFI_HANDLE image, EFI_SYSTEM_TABLE *system_table) {
    (void)system_table;
    EFI_STATUS status = gBS->SetWatchdogTimer(0, 0, 0, NULL);
    if (EFI_ERROR(status)) {
        Print(L"Cannot disable watchdog: %r\r\n", status);
        return status;
    }

    enum game_action action = CONTINUE_GAME;
    status = run_game(boot_seed(), &action);
    if (!EFI_ERROR(status) && action == START_WINDOWS) {
        status = boot_windows(image);
    } else if (EFI_ERROR(status)) {
        Print(L"Game stopped: %r\r\n", status);
    }

    Print(L"BOOT OR DIE: returning to firmware\r\n");
    return status;
}
