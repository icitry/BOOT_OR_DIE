#ifndef BOD_SESSION_H
#define BOD_SESSION_H

#include "../game/game.h"
#include <Uefi.h>

EFI_STATUS run_game(uint32_t seed, enum game_action *action);

#endif
