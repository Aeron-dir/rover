#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>
#include "protocol.h"

constexpr int WIFI_CHANNEL = 1;

// Rover MAC: 58:2A:BD:D3:02:94
uint8_t roverAddress[6] = {0x58, 0x2A, 0xBD, 0xD3, 0x02, 0x94};
bool connectionReady = false;

// Joystick pins (GPIO 34 has no internal pull-up).
constexpr int JOYSTICK_X = 32;
constexpr int JOYSTICK_Y = 33;
constexpr int JOYSTICK_BTN = 25;

constexpr unsigned long READ_INTERVAL = 100;
constexpr unsigned long DEBOUNCE_INTERVAL = 30;
unsigned long lastReadTime = 0;
unsigned long lastButtonChange = 0;

bool rawButton = HIGH;
bool stableButton = HIGH;
ControlMode controlMode = ControlMode::Drive;
bool waitingForNeutral = true;

// Original joystick calibration.
constexpr int ADC_MIN = 0;
constexpr int ADC_MAX = 4095;
constexpr int X_CENTER = 1858;
constexpr int Y_CENTER = 1848;
constexpr int DEADZONE = 50;
constexpr int OUTPUT_MIN = -255;
constexpr int OUTPUT_MAX = 255;
 
// Change either sign to -1 if an arm axis is reversed.
constexpr int ARM_DIRECTION = 1;
constexpr int CLAW_DIRECTION = 1;

int normalizeAxis(int rawValue, int center) {
    int upperBound = center + DEADZONE;
    int lowerBound = center - DEADZONE;
    int difference = rawValue - center;

    if (abs(difference) <= DEADZONE) {
        return 0;
    } else if (difference > 0) {
        return constrain(map(rawValue, upperBound, ADC_MAX, 0, OUTPUT_MAX), 0, OUTPUT_MAX);
    } else {
        return constrain(map(rawValue, ADC_MIN, lowerBound, OUTPUT_MIN, 0), OUTPUT_MIN, 0);
    }
}

MotorCommands calculateMotorCommands(int throttle, int steering) {

    MotorCommands result{};

    int left = throttle + steering;
    int right = throttle - steering;

    int inputMagnitude = max(abs(throttle), abs(steering));

    int outputMagnitude = max(abs(left), abs(right));

    if (outputMagnitude == 0) {
        return result;
    }

    result.left = left * inputMagnitude / outputMagnitude;
    result.right = right * inputMagnitude / outputMagnitude;

    return result;
}

// Poll continuously, independently of the 100 ms transmission interval.
void updateButton() {
    bool reading = digitalRead(JOYSTICK_BTN);
    unsigned long now = millis();

    if (reading != rawButton) {
        rawButton = reading;
        lastButtonChange = now;
    }

    if (rawButton != stableButton && now - lastButtonChange >= DEBOUNCE_INTERVAL) {
        stableButton = rawButton;

        // Toggle only on a stable falling edge, not on release.
        if (stableButton == LOW) {
            controlMode = controlMode == ControlMode::Drive
                ? ControlMode::Arm : ControlMode::Drive;
            waitingForNeutral = true;
            Serial.println(controlMode == ControlMode::Drive
                ? "DRIVING MODE - center joystick" : "ARM MODE - center joystick");
        }
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(JOYSTICK_X, INPUT);
    pinMode(JOYSTICK_Y, INPUT);
    pinMode(JOYSTICK_BTN, INPUT_PULLUP);
    rawButton = stableButton = digitalRead(JOYSTICK_BTN);
    lastButtonChange = millis();

    WiFi.mode(WIFI_STA);
    esp_err_t status = esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);
    if (status != ESP_OK) {
        Serial.println("Channel configuration failed!");
        return;
    }

    if (esp_now_init() != ESP_OK) {
        Serial.println("ESP-NOW initialization failed!");
        return;
    }

    uint8_t mac[6];
    if (esp_wifi_get_mac(WIFI_IF_STA, mac) == ESP_OK) {
        Serial.printf("MAC: " MACSTR "\n", MAC2STR(mac));
    }

    esp_now_peer_info_t rover{};
    memcpy(rover.peer_addr, roverAddress, sizeof(roverAddress));
    rover.channel = WIFI_CHANNEL;
    rover.ifidx = WIFI_IF_STA;
    rover.encrypt = false;

    if (esp_now_add_peer(&rover) != ESP_OK) {
        Serial.println("Failed to add peer!");
        return;
    }

    connectionReady = true;
    Serial.println("Controller initialized! DRIVING MODE - center joystick");
}

void loop() {
    if (!connectionReady) {
        return;
    }

    updateButton();
    unsigned long now = millis();
    if (now - lastReadTime < READ_INTERVAL) {
        return;
    }
    lastReadTime = now;

    int rawX = analogRead(JOYSTICK_X);
    int rawY = analogRead(JOYSTICK_Y);
    int normX = normalizeAxis(rawX, X_CENTER);
    int normY = normalizeAxis(rawY, Y_CENTER);

    // Always transmit the mode, even while the joystick is not ready.
    RoverCommands commands{};
    commands.mode = controlMode;

    if (waitingForNeutral && normX == 0 && normY == 0) {
        waitingForNeutral = false;
    }

    commands.ready = waitingForNeutral ? 0 : 1;
    if (commands.ready) {
        if (controlMode == ControlMode::Drive) {
            commands.motors = calculateMotorCommands(normY, normX);
        } else {
            commands.arm.arm = normY * ARM_DIRECTION;
            commands.arm.claw = normX * CLAW_DIRECTION;
        }
    }

    const uint8_t* data = reinterpret_cast<const uint8_t*>(&commands);
    if (esp_now_send(roverAddress, data, sizeof(commands)) != ESP_OK) {
        Serial.println("Transmission request failed!");
    }

    Serial.printf("%s | READY:%d | X:%d Y:%d | L:%d R:%d | ARM:%d CLAW:%d\n",
        controlMode == ControlMode::Drive ? "DRIVE" : "ARM",
        commands.ready, rawX, rawY,
        commands.motors.left, commands.motors.right,
        commands.arm.arm, commands.arm.claw);
}
