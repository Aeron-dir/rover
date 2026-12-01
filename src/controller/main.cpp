#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>
#include "protocol.h"

constexpr int WIFI_CHANNEL = 1;

// Controller MAC Address: 70:4B:CA:03:51:24
// Rover MAC Address: 58:2A:BD:D3:02:94
uint8_t roverAddress[6] = {
    0x58, 0x2A, 0xBD, 0xD3, 0x02, 0x94
};

bool connectionReady = false;

// Joystick pin declaration.
constexpr int JOYSTICK_X = 32;
constexpr int JOYSTICK_Y = 33;

constexpr unsigned long READ_INTERVAL = 100;

unsigned long lastReadTime = 0;

// Joystick calibration.
constexpr int ADC_MIN = 0;
constexpr int ADC_MAX = 4095;

constexpr int X_CENTER = 1820;
constexpr int Y_CENTER = 1725;

constexpr int DEADZONE = 250;

constexpr int OUTPUT_MIN = -255;
constexpr int OUTPUT_MAX = 255;


int normalizeAxis(int rawValue, int center) {

    int upperBound = center + DEADZONE;
    int lowerBound = center - DEADZONE;

    int difference = rawValue - center;

    if (abs(difference) <= DEADZONE) {
        // DO nothing.
        return 0;
    }
    else if (difference > 0) {
        return constrain(map(rawValue, upperBound, ADC_MAX, 0 , OUTPUT_MAX), 0, OUTPUT_MAX);
    }
    else {
        return constrain(map(rawValue, ADC_MIN, lowerBound, OUTPUT_MIN, 0), OUTPUT_MIN, 0);
    }
}

MotorCommands calculateMotorCommands(int throttle, int steering) {
    MotorCommands result{};

    result.left = throttle + steering;
    result.right = throttle - steering;

    int magnitude = max(abs(result.left), abs(result.right));

    if (magnitude > OUTPUT_MAX)
    {
        result.left = result.left * OUTPUT_MAX / magnitude;
        result.right = result.right * OUTPUT_MAX / magnitude;
    }

    return result;
}



void setup() {
    Serial.begin(115200);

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

    // MAC Address Retrieval
    uint8_t mac[6];

    if (esp_wifi_get_mac(WIFI_IF_STA, mac) == ESP_OK) {
        Serial.printf("MAC: " MACSTR "\n", MAC2STR(mac));
    }
    else {
        Serial.println("MAC address retrieval failed!"); 
    }



    esp_now_peer_info_t rover{};
    
    memcpy(rover.peer_addr, roverAddress, sizeof(roverAddress));
    rover.channel = WIFI_CHANNEL;
    rover.ifidx = WIFI_IF_STA;
    rover.encrypt = false;

    esp_err_t peer = esp_now_add_peer(&rover);
    if (peer != ESP_OK) {
        Serial.println("Failed to add peer!");
        return;
    } 
    else {
        connectionReady = true;
        Serial.println("Peer successfully added!");

    }

    pinMode(JOYSTICK_X, INPUT);
    pinMode(JOYSTICK_Y, INPUT);

    Serial.println("Controller initialized!");

}

void loop() {
    if (!connectionReady) {
        return;
    }

    if (millis() - lastReadTime >= READ_INTERVAL) {
        lastReadTime = millis();

        int rawX = analogRead(JOYSTICK_X);
        int rawY = analogRead(JOYSTICK_Y);

        int normX = normalizeAxis(rawX, X_CENTER);
        int normY = normalizeAxis(rawY, Y_CENTER);

        MotorCommands motorCommands = calculateMotorCommands(normY, normX);

        Serial.printf("JOYSTICK - RAW X: %d | RAW Y: %d | NORM X: %d | NORM Y: %d | LEFT: %d | RIGHT: %d\n", rawX, rawY, normX, normY, motorCommands.left, motorCommands.right);

        const uint8_t* command = reinterpret_cast<const uint8_t*>(&motorCommands);
        esp_err_t transmission = esp_now_send(roverAddress, command, sizeof(motorCommands));
        if (transmission != ESP_OK) {
            Serial.println("Transmission request failed!");
        }
    }

    // WASD-block
    /* if (Serial.available() > 0) {
        char input = Serial.read();
        switch (input) {
            case 'w':
            case 'a':
            case 's':
            case 'd':
            case 'x': {
                uint8_t command = static_cast<uint8_t>(input);
                esp_err_t transmission = esp_now_send(
                    roverAddress,
                    &command,
                    sizeof(command)
                );
                if (transmission == ESP_OK) {
                    Serial.println("Transmission requested!");
                }
                else {
                    Serial.println("Transmission request failed!");
                }
                break;
            }
            default:
                Serial.println("Invalid command.");
                break;
        }
    }
    */
}