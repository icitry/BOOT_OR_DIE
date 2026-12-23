#ifndef BOD_INPUT_H
#define BOD_INPUT_H

#include <stdint.h>

typedef uint32_t input_bits;

enum {
    IN_FORWARD = 1u << 0,
    IN_BACK = 1u << 1,
    IN_LEFT = 1u << 2,
    IN_RIGHT = 1u << 3,
    IN_FIRE = 1u << 4,
    IN_USE = 1u << 5,
    IN_ENTER = 1u << 6,
    IN_ESCAPE = 1u << 7,
    IN_HELP = 1u << 8,
    IN_MAP = 1u << 9,
    IN_NEW_MAP = 1u << 10
};

#endif
