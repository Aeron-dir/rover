#include <Arduino.h>
#include "motors.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

// MAC Address: 58:2a:bd:d3:02:94

// Standardized duration.
constexpr unsigned long MOVEMENT_DURATION = 300;

// Record time.
unsigned long startTime;

// Persitent movement state.
bool movement = false;

// WiFi channel declaration.
constexpr int WIFI_CHANNEL = 1;


// Controller MAC Address: 70:4B:CA:03:51:24
// Rover MAC Address: 58:2A:BD:D3:02:94
uint8_t controllerAddress[6] = {
    0x70, 0x4B, 0xCA, 0x03, 0x51, 0x24
};

QueueHandle_t commandQueue = nullptr;


void onReceive(
    const esp_now_recv_info_t* info,
    const uint8_t* data,
    int len
) {
    if (len != sizeof(uint8_t)) {
        return;
    }

    if (memcmp(controllerAddress, info->src_addr, sizeof(controllerAddress)) != 0) {
        return;
    }
    
    uint8_t message = data[0];  
    xQueueOverwrite(commandQueue, &message);
}

void processCommand(char command) {
    switch (command) {
        case 'w':
            Motors::drive(180, 180);
            movement = true;
            startTime = millis();
            Serial.println("FORWARD!");
            break;
        case 's':
            Motors::drive(-180, -180);
            movement = true;
            startTime = millis();
            Serial.println("REVERSE!");
            break;
        case 'a':
            Motors::drive(-180, 180);
            movement = true;
            startTime = millis();
            Serial.println("LEFT!");
            break;
        case 'd':
            Motors::drive(180, -180);
            movement = true;
            startTime = millis();
            Serial.println("RIGHT!");
            break;
        case 'x':
            Motors::stop();
            movement = false;
            Serial.println("STOP!");
            break;
        default:
            Serial.println("Invalid command.");
            break;
    }
}

void setup() {
    Serial.begin(115200);

    Motors::begin();

    WiFi.mode(WIFI_STA);

    esp_err_t status = esp_wifi_set_channel(
        WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE
    );

    if (status != ESP_OK) {
        Serial.println("Channel configuration failed!");
        return;
    }

    status = esp_now_init();

    if (status != ESP_OK) {
        Serial.println("ESP-NOW initialization failed!");
        return;
    }


    // MAC Address
    uint8_t mac[6];

    if (esp_wifi_get_mac(WIFI_IF_STA, mac) == ESP_OK) {
        Serial.printf("MAC: " MACSTR "\n", MAC2STR(mac));
    }
    else {
        Serial.println("MAC address retrieval failed!"); 
    }



    commandQueue = xQueueCreate(1, sizeof(uint8_t));

    if (commandQueue == nullptr) {
    Serial.println("Queue creation failed!");
    return;
    }

    status = esp_now_register_recv_cb(onReceive);

    if (status != ESP_OK) {
        Serial.println("Receive registration failed!");
        return;
    }
    Serial.println("Receive callback registered successfully!");

}

void loop() {
    uint8_t receivedCommand;
    if (commandQueue != nullptr && xQueueReceive(commandQueue, &receivedCommand, 0) == pdTRUE) {

        char command = static_cast<char>(receivedCommand);
        processCommand(command);
    }

    if (Serial.available() > 0) {
        char command = Serial.read();
        processCommand(command);
    }

    if (movement && millis() - startTime >= MOVEMENT_DURATION) {
        Motors::stop();
        movement = false;
    }
}