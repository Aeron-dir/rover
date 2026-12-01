#include <Arduino.h>
#include "motors.h"

// Rear motors TB6612FNG
constexpr int REAR_LEFT_A = 32;
constexpr int REAR_LEFT_B = 33;
constexpr int REAR_LEFT_PWM = 25;

constexpr int REAR_RIGHT_A = 27;
constexpr int REAR_RIGHT_B = 26;
constexpr int REAR_RIGHT_PWM = 14;

constexpr int STBY = 23;

// Front motors L9110H
constexpr int FRONT_LEFT_A = 16;
constexpr int FRONT_LEFT_B = 17;

constexpr int FRONT_RIGHT_A = 18;
constexpr int FRONT_RIGHT_B = 19;


namespace {

    // TB6612FNG
    void setRearMotor(
        int pinA,
        int pinB,
        int pwmPin,
        int command
    ) {
        int speed = abs(constrain(command, -255, 255));

        analogWrite(pwmPin, 0);

        if (command > 0) {
            digitalWrite(pinA, HIGH);
            digitalWrite(pinB, LOW);
        }
        else if (command < 0) {
            digitalWrite(pinA, LOW);
            digitalWrite(pinB, HIGH);
        }
        else {
            digitalWrite(pinA, LOW);
            digitalWrite(pinB, LOW);
        }

        analogWrite(pwmPin, speed);
    }


    // L9110H
    void setFrontMotor(
        int pinA,
        int pinB,
        int command
    ) {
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

        pinMode(STBY, OUTPUT);
        digitalWrite(STBY, LOW);

        pinMode(REAR_LEFT_A, OUTPUT);
        pinMode(REAR_LEFT_B, OUTPUT);
        pinMode(REAR_LEFT_PWM, OUTPUT);

        pinMode(REAR_RIGHT_A, OUTPUT);
        pinMode(REAR_RIGHT_B, OUTPUT);
        pinMode(REAR_RIGHT_PWM, OUTPUT);

        pinMode(FRONT_LEFT_A, OUTPUT);
        pinMode(FRONT_LEFT_B, OUTPUT);

        pinMode(FRONT_RIGHT_A, OUTPUT);
        pinMode(FRONT_RIGHT_B, OUTPUT);

        stop();

        digitalWrite(STBY, HIGH);
    }


    void drive(int leftCommand, int rightCommand) {

        setRearMotor(
            REAR_LEFT_A,
            REAR_LEFT_B,
            REAR_LEFT_PWM,
            leftCommand
        );

        setRearMotor(
            REAR_RIGHT_A,
            REAR_RIGHT_B,
            REAR_RIGHT_PWM,
            rightCommand
        );

        setFrontMotor(
            FRONT_LEFT_A,
            FRONT_LEFT_B,
            leftCommand
        );

        setFrontMotor(
            FRONT_RIGHT_A,
            FRONT_RIGHT_B,
            rightCommand
        );
    }


    void stop() {
        drive(0, 0);
    }
}
