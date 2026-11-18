#include <Arduino.h>
#include "motors.h"

void setup() {
    Serial.begin(115200);

    Motors::begin();

    Serial.println("Rover initialized!");
    
}

void loop() {
    if (Serial.available() > 0) {
        char input = Serial.read();

        bool movement = false;

        switch (input) {
            case 'f':
                Motors::drive(1, 1);
                movement = true;
                Serial.println("FORWARD!");
                break;
            case 'b':
                Motors::drive(-1, -1);
                movement = true;
                Serial.println("BACKWARD!");
                break;
            case 'l':
                Motors::drive(-1, 1);
                movement = true;
                Serial.println("LEFT!");
                break;
            case 'r':
                Motors::drive(1, -1);
                movement = true;
                Serial.println("RIGHT!");
                break;
            case 's':
                Motors::stop();
                Serial.println("STOP!");
                break;
            default:
                Serial.println("Invalid command.");
                break;
        }

        if (movement) {
            delay(300);
            Motors::stop();
        }
    }
}
