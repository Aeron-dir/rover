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
constexpr int AUTO_BTN = 26;

constexpr unsigned long READ_INTERVAL = 100;
constexpr unsigned long DEBOUNCE_INTERVAL = 30;
unsigned long lastReadTime = 0;
unsigned long lastButtonChange = 0;

bool rawButton = HIGH;
bool stableButton = HIGH;
bool autoRawButton = HIGH;
bool autoStableButton = HIGH;
unsigned long autoLastButtonChange = 0;
ControlMode controlMode = ControlMode::Drive;
bool waitingForNeutral = true;

// Original joystick calibration.
constexpr int ADC_MIN = 0;
constexpr int ADC_MAX = 4095;
constexpr int X_CENTER = 1728;
constexpr int Y_CENTER = 1725;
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

// Steering refinement from the previous drivetrain task.
MotorCommands calculateMotorCommands(int throttle, int steering) {
    MotorCommands result{};
    int left = throttle + steering;
    int right = throttle - steering;
    int inputMagnitude = max(abs(throttle), abs(steering));
    int outputMagnitude = max(abs(left), abs(right));
    if (outputMagnitude == 0) return result;
    result.left = left * inputMagnitude / outputMagnitude;
    result.right = right * inputMagnitude / outputMagnitude;
    return result;
}

const char* modeName(ControlMode mode) {
    switch (mode) {
        case ControlMode::Drive: return "DRIVE";
        case ControlMode::Arm: return "ARM";
        case ControlMode::Auto: return "AUTO";
    }
    return "UNKNOWN";
}

void selectMode(ControlMode mode) {
    controlMode = mode;
    waitingForNeutral = true;
    Serial.printf("%s MODE - center joystick\n", modeName(mode));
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
            selectMode(controlMode == ControlMode::Drive
                ? ControlMode::Arm : ControlMode::Drive);
        }
    }
}

// Separate momentary button: toggle DRIVE <-> AUTO.
// Ignore the button in ARM mode. A joystick click also exits AUTO.
void updateAutoButton() {
    bool reading = digitalRead(AUTO_BTN);
    unsigned long now = millis();
    if (reading != autoRawButton) {
        autoRawButton = reading;
        autoLastButtonChange = now;
    }
    if (autoRawButton != autoStableButton &&
        now - autoLastButtonChange >= DEBOUNCE_INTERVAL) {
        autoStableButton = autoRawButton;
        if (autoStableButton == LOW) {
            if (controlMode == ControlMode::Auto) selectMode(ControlMode::Drive);
            else if (controlMode == ControlMode::Drive) selectMode(ControlMode::Auto);
            else Serial.println("Select DRIVE before enabling AUTO");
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
    pinMode(AUTO_BTN, INPUT_PULLUP);
    autoRawButton = autoStableButton = digitalRead(AUTO_BTN);
    autoLastButtonChange = millis();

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
    updateAutoButton();
    unsigned long now = millis();
    if (now - lastReadTime < READ_INTERVAL) {
        return;
    }
    lastReadTime = now;

    int rawX = analogRead(JOYSTICK_X);
    int rawY = analogRead(JOYSTICK_Y);
    int normX = normalizeAxis(rawX, X_CENTER);
    int normY = normalizeAxis(rawY, Y_CENTER);

    // Stick deflection is an additional emergency exit from active AUTO.
    // Require neutral again before any manual driving resumes.
    if (controlMode == ControlMode::Auto && !waitingForNeutral &&
        (normX != 0 || normY != 0)) {
        selectMode(ControlMode::Drive);
    }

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
        } else if (controlMode == ControlMode::Arm) {
            commands.arm.arm = normY * ARM_DIRECTION;
            commands.arm.claw = normX * CLAW_DIRECTION;
        }
    }

    const uint8_t* data = reinterpret_cast<const uint8_t*>(&commands);
    if (esp_now_send(roverAddress, data, sizeof(commands)) != ESP_OK) {
        Serial.println("Transmission request failed!");
    }

    Serial.printf("%s | READY:%d | X:%d Y:%d | L:%d R:%d | ARM:%d CLAW:%d\n",
        modeName(controlMode),
        commands.ready, rawX, rawY,
        commands.motors.left, commands.motors.right,
        commands.arm.arm, commands.arm.claw);
}
