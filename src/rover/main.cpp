#include <Arduino.h>
#include "motors.h"

// Standardized duration.
constexpr unsigned long MOVEMENT_DURATION = 300;

// Record time.
unsigned long startTime;

// Persitent movement state.
bool movement = false;

void setup() {
    Serial.begin(115200);

    Motors::begin();

    Serial.println("Rover initialized!");
}

void loop() {

    if (Serial.available() > 0) {
        char input = Serial.read();

        switch (input) {
            case 'f':
                Motors::drive(200, 200);
                movement = true;
                startTime = millis();
                Serial.println("FORWARD!");
                break;
            case 'b':
                Motors::drive(-200, -200);
                movement = true;
                startTime = millis();
                Serial.println("BACKWARD!");
                break;
            case 'l':
                Motors::drive(-200, 200);
                movement = true;
                startTime = millis();
                Serial.println("LEFT!");
                break;
            case 'r':
                Motors::drive(200, -200);
                movement = true;
                startTime = millis();
                Serial.println("RIGHT!");
                break;
            case 's':
                Motors::stop();
                movement = false;
                Serial.println("STOP!");
                break;
            case '1':
                Motors::drive(100, 100);
                movement = true;
                startTime = millis();
                Serial.println("TEST1! - Low forward output");
                break;
            case '2':
                Motors::drive(180, 180);
                movement = true;
                startTime = millis();
                Serial.println("TEST2! - Reduced forward output");
                break;
            case '3':
                Motors::drive(255, 255);
                movement = true;
                startTime = millis();
                Serial.println("TEST3! - Maximum forward output");
                break;
            case '4':
                Motors::drive(-180, -180);
                movement = true;
                startTime = millis();
                Serial.println("TEST4! - Reverse");
                break;
            case '5':
                Motors::drive(100, 200);
                movement = true;
                startTime = millis();
                Serial.println("TEST5! - Gradual left turn when driving on the ground");
                break;
            case '6':
                Motors::drive(200, 100);
                movement = true;
                startTime = millis();
                Serial.println("TEST6! - Gradual right turn when driving on the ground");
                break;
            default:
                Serial.println("Invalid command.");
                break;
        }
    }

    if (movement && millis() - startTime >= MOVEMENT_DURATION) {
        Motors::stop();
        movement = false;
    }
}