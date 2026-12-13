#pragma once
#include <stdint.h>

struct MotorCommands {
    int16_t left;
    int16_t right;
};

struct ArmCommands {
    int16_t arm;
    int16_t claw;
};

enum class ControlMode : uint8_t {
    Drive = 0,
    Arm = 1,
    Auto = 2
};

struct RoverCommands {
    MotorCommands motors;
    ArmCommands arm;
    ControlMode mode;
    uint8_t ready;  // 0 = wait for neutral, 1 = controls active.
};

static_assert(sizeof(MotorCommands) == 4, "Unexpected MotorCommands size");
static_assert(sizeof(ArmCommands) == 4, "Unexpected ArmCommands size");
static_assert(sizeof(RoverCommands) == 10, "Unexpected RoverCommands size");
