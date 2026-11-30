#pragma once
#include <stdint.h>

struct MotorCommands {
    int16_t left;
    int16_t right;
};

static_assert(sizeof(MotorCommands) == 4);