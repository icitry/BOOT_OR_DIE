#include "console.h"
#include <Library/UefiBootServicesTableLib.h>

static input_bits decode_key(EFI_INPUT_KEY key) {
    switch (key.ScanCode) {
        case SCAN_ESC:
            return IN_ESCAPE;
        case SCAN_UP:
            return IN_FORWARD;
        case SCAN_DOWN:
            return IN_BACK;
        case SCAN_LEFT:
            return IN_LEFT;
        case SCAN_RIGHT:
            return IN_RIGHT;
    }

    CHAR16 letter = key.UnicodeChar;
    if (letter >= L'A' && letter <= L'Z') {
        letter = (CHAR16)(letter - L'A' + L'a');
    }

    switch (letter) {
        case 27:
            return IN_ESCAPE;
        case L'w':
            return IN_FORWARD;
        case L's':
            return IN_BACK;
        case L'a':
            return IN_LEFT;
        case L'd':
            return IN_RIGHT;
        case L' ':
            return IN_FIRE;
        case L'e':
            return IN_USE;
        case L'h':
            return IN_HELP;
        case L'm':
            return IN_MAP;
        case L'n':
            return IN_NEW_MAP;
        case L'\r':
            return IN_ENTER;
        default:
            return 0;
    }
}

EFI_STATUS poll_input(input_bits *pressed) {
    *pressed = 0;

    for (UINTN count = 0; count < 64; ++count) {
        EFI_INPUT_KEY key;
        EFI_STATUS status = gST->ConIn->ReadKeyStroke(gST->ConIn, &key);
        if (status == EFI_NOT_READY) {
            return EFI_SUCCESS;
        }

        if (EFI_ERROR(status)) {
            return status;
        }

        *pressed |= decode_key(key);
    }

    return EFI_SUCCESS;
}

EFI_STATUS wait_input(EFI_EVENT tick) {
    EFI_EVENT events[] = {[0] = gST->ConIn->WaitForKey, [1] = tick};
    UINTN ready;
    return gBS->WaitForEvent(tick ? 2 : 1, events, &ready);
}

EFI_STATUS wait_dismiss(void) {
    for (;;) {
        EFI_STATUS status = wait_input(NULL);
        if (EFI_ERROR(status)) {
            return status;
        }

        input_bits pressed;
        status = poll_input(&pressed);
        if (EFI_ERROR(status) || (pressed & (IN_ESCAPE | IN_ENTER))) {
            return status;
        }
    }
}
