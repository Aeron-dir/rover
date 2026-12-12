#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include "arm.h"

// I2C pins.
constexpr int SDA_PIN = 21;
constexpr int SCL_PIN = 22;

// PCA9685 configuration.
constexpr int PWM_ADDRESS = 0x40;
constexpr int PWM_FREQUENCY = 50;

// Servo channels.
constexpr int CLAW_CHANNEL = 0;
constexpr int ARM_CHANNEL = 1;

// Claw calibration.
constexpr int CLAW_MIN = 162;
constexpr int CLAW_MAX = 365;
constexpr int CLAW_START = 300;

// Arm calibration.
constexpr int ARM_MIN = 215;
constexpr int ARM_MAX = 510;
constexpr int ARM_PARK = 510;

// Movement configuration.
constexpr int ARM_STEP = 2;
constexpr int CLAW_STEP = 2;

constexpr unsigned long UPDATE_INTERVAL = 20;



namespace {

    Adafruit_PWMServoDriver pwm(PWM_ADDRESS);

    // Currently commanded positions.
    int clawPosition = CLAW_START;
    int armPosition = ARM_PARK;

    // Target positions.
    int clawTarget = CLAW_START;
    int armTarget = ARM_PARK;

    // States.
    bool clawEnabled = false;
    bool armEnabled = false;

    // Movement timing.
    unsigned long lastUpdateTime = 0;

}


namespace Arm {

    int getClawPosition() {
        return clawPosition;
    }

    int getArmPosition() {
        return armPosition;
    }

    void update() {
        if (millis() - lastUpdateTime < UPDATE_INTERVAL) {
            return;
        }

        lastUpdateTime = millis();

        if (armEnabled && armPosition != armTarget) {
            if (armPosition < armTarget) {
                armPosition = min(armPosition + ARM_STEP, armTarget);
            } else {
                armPosition = max(armPosition - ARM_STEP, armTarget);
            }

            pwm.setPWM(ARM_CHANNEL, 0, armPosition);
        }

        if (clawEnabled && clawPosition != clawTarget) {
            if (clawPosition < clawTarget) {
                clawPosition = min(clawPosition + CLAW_STEP, clawTarget);
            } else {
                clawPosition = max(clawPosition - CLAW_STEP, clawTarget);
            }

            pwm.setPWM(CLAW_CHANNEL, 0, clawPosition);
        }
    }

    void setClaw(int position) {
        clawTarget = constrain(position, CLAW_MIN, CLAW_MAX);

        if (!clawEnabled) {
            clawPosition = clawTarget;
            pwm.setPWM(CLAW_CHANNEL, 0, clawPosition);
            clawEnabled = true;
        }
    }

    void setArm(int position) {
        armTarget = constrain(position, ARM_MIN, ARM_MAX);

        if (!armEnabled) {
            armPosition = armTarget;
            pwm.setPWM(ARM_CHANNEL, 0, armPosition);
            armEnabled = true;
        }
    }

    void moveClaw(int amount) {
        if (clawEnabled) {
            setClaw(clawTarget + amount);
        }
    }

    void moveArm(int amount) {
        if (armEnabled) {
            setArm(armTarget + amount);
        }
    }

    void resetClaw() {
        setClaw(CLAW_START);
    }

    void park() {
        setArm(ARM_PARK);
    }

    // Enable only servos that have not yet received a position command.
    void enable() {
        if (!armEnabled) {
            park();
        }
        if (!clawEnabled) {
            resetClaw();
        }
    }

    // Cancel pending movement without enabling or releasing either servo.
    void hold() {
        armTarget = armPosition;
        clawTarget = clawPosition;
    }

    bool begin() {

        Wire.begin(SDA_PIN, SCL_PIN);

        if (!pwm.begin()) {
            Serial.println("PCA9685 not found!");
            return false;
        }

        pwm.setPWMFreq(PWM_FREQUENCY);

        for (int i = 0; i < 16; i++) {
            pwm.setPWM(i, 0, 4096);
        }


        return true;
    }

}
