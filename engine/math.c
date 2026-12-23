#include "fixed.h"

static const fixed quarter_sine[TURN / 4 + 1] = {
    0,     1608,  3216,  4821,  6424,  8022,  9616,  11204, 12785, 14359, 15924, 17479, 19024,
    20557, 22078, 23586, 25080, 26558, 28020, 29466, 30893, 32303, 33692, 35062, 36410, 37736,
    39040, 40320, 41576, 42806, 44011, 45190, 46341, 47464, 48559, 49624, 50660, 51665, 52639,
    53581, 54491, 55368, 56212, 57022, 57798, 58538, 59244, 59914, 60547, 61145, 61705, 62228,
    62714, 63162, 63572, 63944, 64277, 64571, 64827, 65043, 65220, 65358, 65457, 65516, 65536};

fixed fixed_sin(int32_t angle) {
    const uint32_t quarter_turn = TURN / 4;

    // A full turn is a power of two, so masking also wraps negative angles.
    uint32_t wrapped = (uint32_t)angle & (TURN - 1);
    uint32_t quadrant = wrapped / quarter_turn, offset = wrapped % quarter_turn;
    fixed value = quarter_sine[(quadrant & 1u) ? quarter_turn - offset : offset];
    return quadrant >= 2 ? -value : value;
}

fixed fixed_cos(int32_t angle) {
    return fixed_sin((int32_t)(((uint32_t)angle + TURN / 4) & (TURN - 1)));
}

int32_t angle_to(fixed dx, fixed dy) {
    int32_t best = 0;
    int64_t best_dot = INT64_MIN;

    for (int32_t angle = 0; angle < TURN; ++angle) {
        int64_t dot = (int64_t)dx * fixed_cos(angle) + (int64_t)dy * fixed_sin(angle);
        if (dot > best_dot) {
            best_dot = dot;
            best = angle;
        }
    }

    return best;
}
