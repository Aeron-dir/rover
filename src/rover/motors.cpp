#include <Arduino.h>
#include "motors.h"

// Rear left motor
constexpr int LEFT_A = 32;
constexpr int LEFT_B = 33;

// Rear right motor
constexpr int RIGHT_A = 27;
constexpr int RIGHT_B = 26;

namespace Motors {

    void begin() {
        pinMode(LEFT_A, OUTPUT);
        pinMode(LEFT_B, OUTPUT);
        pinMode(RIGHT_A, OUTPUT);
        pinMode(RIGHT_B, OUTPUT);

        digitalWrite(LEFT_A, LOW);
        digitalWrite(LEFT_B, LOW);
        digitalWrite(RIGHT_A, LOW);
        digitalWrite(RIGHT_B, LOW);
    }

    void drive(int leftSpeed, int rightSpeed) {
        if (leftSpeed > 0) {
            digitalWrite(LEFT_A, HIGH);
            digitalWrite(LEFT_B, LOW);
        } 
        else if (leftSpeed < 0) {
            digitalWrite(LEFT_A, LOW);
            digitalWrite(LEFT_B, HIGH);
        }
        else {
            digitalWrite(LEFT_A, LOW);
            digitalWrite(LEFT_B, LOW);
        }


        if (rightSpeed > 0) {
            digitalWrite(RIGHT_A, HIGH);
            digitalWrite(RIGHT_B, LOW);
        } 
        else if (rightSpeed < 0) {
            digitalWrite(RIGHT_A, LOW);
            digitalWrite(RIGHT_B, HIGH);
        }
        else {
            digitalWrite(RIGHT_A, LOW);
            digitalWrite(RIGHT_B, LOW);
        }
    }

    void stop() {
        digitalWrite(LEFT_A, LOW);
        digitalWrite(LEFT_B, LOW);
        digitalWrite(RIGHT_A, LOW);
        digitalWrite(RIGHT_B, LOW);
    }
}
