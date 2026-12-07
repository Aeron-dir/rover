
#include <Arduino.h>
#include "motors.h"

// Rear motors - DRV8833
constexpr int REAR_LEFT_A = 32;
constexpr int REAR_LEFT_B = 33;

constexpr int REAR_RIGHT_A = 27;
constexpr int REAR_RIGHT_B = 26;

// DRV8833 enable pin (EEP)
constexpr int SLEEP = 23;


namespace {

    // DRV8833 motor control
    void setMotor(int pinA, int pinB, int command) {

        command = constrain(command, -255, 255);
        int speed = abs(command);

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

        // Disable driver during initialization
        pinMode(SLEEP, OUTPUT);
        digitalWrite(SLEEP, LOW);

        // Rear left motor
        pinMode(REAR_LEFT_A, OUTPUT);
        pinMode(REAR_LEFT_B, OUTPUT);

        // Rear right motor
        pinMode(REAR_RIGHT_A, OUTPUT);
        pinMode(REAR_RIGHT_B, OUTPUT);

        stop();

        // Enable DRV8833
        digitalWrite(SLEEP, HIGH);
        delay(2);
    }


    void drive(int leftCommand, int rightCommand) {

        setMotor(
            REAR_LEFT_A,
            REAR_LEFT_B,
            leftCommand
        );

        setMotor(
            REAR_RIGHT_A,
            REAR_RIGHT_B,
            rightCommand
        );
    }


    void stop() {
        drive(0, 0);
    }
}
