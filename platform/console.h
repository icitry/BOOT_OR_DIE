#ifndef BOD_CONSOLE_H
#define BOD_CONSOLE_H

#include "../game/input.h"
#include <Uefi.h>

EFI_STATUS poll_input(input_bits *pressed);
EFI_STATUS wait_input(EFI_EVENT tick);
EFI_STATUS wait_dismiss(void);

#endif
