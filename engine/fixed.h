#ifndef BOD_FIXED_H
#define BOD_FIXED_H

#include <stdint.h>

typedef int32_t fixed;

enum { ONE = 65536, TURN = 256 };

// Widen the intermediate to retain the fractional bits during multiplication.
static inline fixed fixed_mul(fixed left, fixed right) {
    return (fixed)((int64_t)left * right / ONE);
}

static inline fixed fixed_div(fixed left, fixed right) {
    return right ? (fixed)((int64_t)left * ONE / right) : 0;
}

static inline fixed fixed_abs(fixed value) {
    if (value == INT32_MIN) {
        return INT32_MAX;
    }

    return value < 0 ? -value : value;
}

fixed fixed_sin(int32_t angle);
fixed fixed_cos(int32_t angle);
int32_t angle_to(fixed dx, fixed dy);

#endif
