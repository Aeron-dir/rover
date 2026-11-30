#include <Arduino.h>
#include "motors.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "protocol.h"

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

bool joystickMode = true;
bool waitingForNeutral = true;


void onReceive(
    const esp_now_recv_info_t* info,
    const uint8_t* data,
    int len
) {

    if (len != sizeof(MotorCommands)) {
        return;
    }

    if (memcmp(controllerAddress, info->src_addr, sizeof(controllerAddress)) != 0) {
        return;
    }

    MotorCommands motorCommands{};

    memcpy(&motorCommands, data, sizeof(motorCommands));

    xQueueOverwrite(commandQueue, &motorCommands);
}

void processCommand(char command) {
    switch (command) {
        case 'w':
            Motors::drive(200, 200);
            movement = true;
            startTime = millis();
            Serial.println("FORWARD!");
            break;
        case 's':
            Motors::drive(-200, -200);
            movement = true;
            startTime = millis();
            Serial.println("REVERSE!");
            break;
        case 'a':
            Motors::drive(-200, 200);
            movement = true;
            startTime = millis();
            Serial.println("LEFT!");
            break;
        case 'd':
            Motors::drive(200, -200);
            movement = true;
            startTime = millis();
            Serial.println("RIGHT!");
            break;
        case 'x':
            if (joystickMode) {
                    joystickMode = false;
                    Serial.println("Switched to Local Controls!");
            }
            Motors::stop();
            movement = false;
            waitingForNeutral = true;
            Serial.println("STOP!");
            break;
        case 'j':
            Motors::stop();
            movement = false;
            joystickMode = true;
            waitingForNeutral = true;
            Serial.println("Switched to Joystick Controls!");
            break;
        default:
            Serial.println("Invalid command.");
            break;
    }
}



void processMotorCommands(MotorCommands command) {
    bool rangeValidationLeft = command.left >= -255 && command.left <= 255;
    bool rangeValidationRight = command.right >= -255 && command.right <= 255;

    if (!rangeValidationLeft || !rangeValidationRight) {
        Serial.println("INVALID MOTOR RANGE!");
        return;
    }

    if (waitingForNeutral) {
        if (command.left == 0 && command.right == 0) {
            waitingForNeutral = false;
            
        }
        return;
    }

    Motors::drive(command.left, command.right);
    if (command.left == 0 && command.right == 0)
    {
        movement = false;
    }
    else {
        movement = true;
        startTime = millis();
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



    commandQueue = xQueueCreate(1, sizeof(MotorCommands));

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
    if (Serial.available() > 0) {
        char command = Serial.read();
        if (!joystickMode || command == 'x' || command == 'j') {
            processCommand(command);
        }
    }

    if (movement && millis() - startTime >= MOVEMENT_DURATION) {
        Motors::stop();
        movement = false;
        if (joystickMode) {
            waitingForNeutral = true;
        }
    }

    MotorCommands command{};
    if (commandQueue != nullptr && xQueueReceive(commandQueue, &command, 0) == pdTRUE) {
        if (joystickMode) {
            processMotorCommands(command);
            Serial.printf("RECEIVED COMMANDS - LEFT: %d | RIGHT: %d\n", command.left, command.right);
        }
    }
}