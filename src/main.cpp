#include <Arduino.h>
#include "motors.h"

void setup() {
    Serial.begin(115200);

    Motors::begin();

    Serial.println("Rover initialized!");
}

void loop() {

    
}
