#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "motors.h"
#include <esp_system.h>



volatile char receivedCommand = '\0';

void onReceive(const esp_now_recv_info_t *info,
               const uint8_t *data,
               int length) {

    if (length == 1) {
        receivedCommand = (char)data[0];
    }
}

void setup() {
    Serial.begin(115200);
    Serial.println("ESP32 BOOTED!");
    Serial.printf("Reset reason: %d\n", esp_reset_reason());

    WiFi.mode(WIFI_STA);
    esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);

    if (esp_now_init() != ESP_OK) {
        Serial.println("ESP-NOW initialization failed!");
        return;
    }

    esp_now_register_recv_cb(onReceive);

    Serial.println("Receiver ready!");
    
    Motors::begin();

    Serial.println("Rover initialized!");
}



const unsigned long MOVE_DURATION = 300;

unsigned long lastMovement = 0;
bool moving = false;


void handleCommand(char command) {

    bool movement = true;

    switch (command) {
        case 'f':
            Motors::drive(1, 1);
            Serial.println("FORWARD!");
            break;

        case 'b':
            Motors::drive(-1, -1);
            Serial.println("BACKWARD!");
            break;

        case 'l':
            Motors::drive(-1, 1);
            Serial.println("LEFT!");
            break;

        case 'r':
            Motors::drive(1, -1);
            Serial.println("RIGHT!");
            break;

        case 's':
            Motors::stop();
            moving = false;
            Serial.println("STOP!");
            return;

        default:
            Serial.println("Invalid command.");
            return;
    }

    if (movement) {
        lastMovement = millis();
        moving = true;
    }
}


void loop() {
    char command = receivedCommand;

    if (command != '\0') {
        receivedCommand = '\0';

        Serial.print("ESP-NOW: ");
        handleCommand(command);
    }

    if (Serial.available() > 0) {
        char input = Serial.read();

        if (input != '\n' && input != '\r') {
            Serial.print("USB Serial: ");
            handleCommand(input);
        }
    }


    if (moving && millis() - lastMovement >= MOVE_DURATION) {
        Motors::stop();
        moving = false;
    }
}
