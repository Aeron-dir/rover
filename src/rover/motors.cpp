#include <Arduino.h>
#include "motors.h"

// Rear left motor
constexpr int LEFT_A = 32;
constexpr int LEFT_B = 33;

// Rear right motor
constexpr int RIGHT_A = 27;
constexpr int RIGHT_B = 26;

namespace {

    void setMotor(int pinA, int pinB, int command) {
        int speed = abs(constrain(command, -255, 255));

        if (command > 0) {
            analogWrite(pinB, 0);
            analogWrite(pinA, speed);
        }
        else if (command < 0) {
            analogWrite(pinA, 0);
            analogWrite(pinB, speed);
        }
        else {
            analogWrite(pinA, 0);
            analogWrite(pinB, 0);
        }
    }
}

namespace Motors {

    void begin() {
        pinMode(LEFT_A, OUTPUT);
        pinMode(LEFT_B, OUTPUT);
        pinMode(RIGHT_A, OUTPUT);
        pinMode(RIGHT_B, OUTPUT);

        stop();
    }

    void drive(int leftCommand, int rightCommand) {
        setMotor(LEFT_A, LEFT_B, leftCommand);
        setMotor(RIGHT_A, RIGHT_B, rightCommand);
    }

    void stop() {
        drive(0, 0);
    }
}