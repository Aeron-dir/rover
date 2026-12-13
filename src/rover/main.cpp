#include <Arduino.h>
#include "motors.h"
#include "arm.h"
#include "sensors.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>
#include <math.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "protocol.h"

constexpr int BUZZER_PIN = 16;
constexpr unsigned long BUZZ_ON = 100;
constexpr unsigned long BUZZ_OFF = 400;

// Autonomous driving: tune on the real track before increasing speed.
constexpr int AUTO_SPEED = 100;
constexpr int AUTO_SLOW_SPEED = 55;
constexpr int AUTO_MAX_STEER = 65;
constexpr int AUTO_MAX_COMMAND = 150;
constexpr float AUTO_GAIN = 2.5f;
constexpr float AUTO_DEADBAND = 3.0f; // cm
constexpr float STOP_DISTANCE = 18.0f; // measured along beam, not body clearance
constexpr float SLOW_DISTANCE = 35.0f;
// Verify with wheels lifted; preserve the existing motor wiring convention.
constexpr int LEFT_FORWARD_SIGN = 1;
constexpr int RIGHT_FORWARD_SIGN = 1;
constexpr int WIFI_CHANNEL = 1;
constexpr unsigned long MOVEMENT_DURATION = 300;
constexpr unsigned long LINK_TIMEOUT = 300;
constexpr int LOCAL_ARM_STEP = 5;
// 10 ticks / 100 ms packet interval matches Arm::update's 2 ticks / 20 ms.
constexpr int MAX_ARM_INCREMENT = 10;

// Controller MAC: 70:4B:CA:03:51:24
uint8_t controllerAddress[6] = {0x70, 0x4B, 0xCA, 0x03, 0x51, 0x24};

// Timestamp is local queue metadata, not part of the wireless packet.
struct ReceivedCommand {
    RoverCommands commands;
    unsigned long receivedAt;
};
QueueHandle_t commandQueue = nullptr;

bool armReady = false;
bool joystickMode = true;
bool waitingForNeutral = true;
ControlMode controlMode = ControlMode::Drive;
bool linkActive = false;
// Require a neutral driving packet after each rover reboot before remote arm enable.
bool driveModeSeen = false;
unsigned long lastPacketTime = 0;
bool autoActive = false;
bool autoBlocked = false; // fault latch: leave AUTO before restarting
bool autoNeedsUpdate = false;
uint32_t lastAutoPair = 0;

bool movement = false;  // Local keyboard drivetrain movement only.
unsigned long startTime = 0;

void onReceive(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
    if (commandQueue == nullptr || info == nullptr || data == nullptr ||
        len != sizeof(RoverCommands)) {
        return;
    }
    if (memcmp(controllerAddress, info->src_addr, sizeof(controllerAddress)) != 0) {
        return;
    }

    ReceivedCommand received{};
    memcpy(&received.commands, data, sizeof(received.commands));
    received.receivedAt = millis();
    xQueueOverwrite(commandQueue, &received);
}

void stopAll() {
    autoActive = false;
    Motors::stop();
    movement = false;
    if (armReady) {
        Arm::hold();
    }
}

bool validRange(int value) {
    return value >= -255 && value <= 255;
}

bool validCommands(const RoverCommands& command) {
    if (command.mode != ControlMode::Drive && command.mode != ControlMode::Arm &&
        command.mode != ControlMode::Auto) {
        return false;
    }
    if (command.ready > 1 || !validRange(command.motors.left) ||
        !validRange(command.motors.right) || !validRange(command.arm.arm) ||
        !validRange(command.arm.claw)) {
        return false;
    }

    bool motorsNeutral = command.motors.left == 0 && command.motors.right == 0;
    bool armNeutral = command.arm.arm == 0 && command.arm.claw == 0;
    if (!command.ready || command.mode == ControlMode::Auto) {
        return motorsNeutral && armNeutral;
    }
    // Reject commands that attempt to operate both subsystems at once.
    return command.mode == ControlMode::Drive ? armNeutral : motorsNeutral;
}

bool isNeutral(const RoverCommands& command) {
    return command.motors.left == 0 && command.motors.right == 0 &&
        command.arm.arm == 0 && command.arm.claw == 0;
}

const char* modeName(ControlMode mode) {
    switch (mode) {
        case ControlMode::Drive: return "DRIVE";
        case ControlMode::Arm: return "ARM";
        case ControlMode::Auto: return "AUTO";
    }
    return "UNKNOWN";
}

void abortAuto(const char* reason) {
    stopAll();
    autoBlocked = true;
    waitingForNeutral = true;
    Serial.printf("AUTO STOP: %s. Toggle AUTO off/on to retry.\n", reason);
}

void updateAutonomous() {
    if (!autoActive) return;
    if (!linkActive || millis() - lastPacketTime >= LINK_TIMEOUT) {
        abortAuto("wireless timeout");
        return;
    }
    Sensors::Distances d = Sensors::getDistances();
    // Check each new reading immediately, even between completed pairs.
    if (!Sensors::fresh(d.left) || !Sensors::fresh(d.right)) {
        abortAuto("missing/stale ultrasonic echo");
        return;
    }
    if (d.left.cm <= STOP_DISTANCE || d.right.cm <= STOP_DISTANCE) {
        abortAuto("wall too close");
        return;
    }
    if (!autoNeedsUpdate && d.pairNumber == lastAutoPair) return;
    autoNeedsUpdate = false;
    lastAutoPair = d.pairNumber;

    float nearest = min(d.left.cm, d.right.cm);
    int base = nearest < SLOW_DISTANCE ? AUTO_SLOW_SPEED : AUTO_SPEED;
    float error = d.right.cm - d.left.cm;
    int correction = 0;
    if (fabsf(error) > AUTO_DEADBAND) {
        // Remove the deadband from the correction to avoid a sudden jump.
        float adjusted = error > 0 ? error - AUTO_DEADBAND : error + AUTO_DEADBAND;
        correction = constrain(static_cast<int>(AUTO_GAIN * adjusted),
                               -AUTO_MAX_STEER, AUTO_MAX_STEER);
    }
    // Left wall closer => positive correction => turn right.
    // Never reverse in autonomous mode.
    int left = constrain(base + correction, 0, AUTO_MAX_COMMAND);
    int right = constrain(base - correction, 0, AUTO_MAX_COMMAND);
    Motors::drive(LEFT_FORWARD_SIGN * left, RIGHT_FORWARD_SIGN * right);
    Serial.printf("AUTO | L:%.1f cm R:%.1f cm | motors %d %d\n",
                  d.left.cm, d.right.cm, left, right);
}

// Convert a normalized joystick value to a signed position increment.
int armIncrement(int command) {
    if (command == 0) {
        return 0;
    }
    int amount = max(1, abs(command) * MAX_ARM_INCREMENT / 255);
    return command > 0 ? amount : -amount;
}

void processArmCommands(const ArmCommands& command) {
    if (!armReady) {
        return;
    }
    // Use current commanded position, not the old target. This prevents
    // queued-up travel, and zero immediately cancels that axis's movement.
    Arm::setArm(Arm::getArmPosition() + armIncrement(command.arm));
    Arm::setClaw(Arm::getClawPosition() + armIncrement(command.claw));
}

void processRoverCommands(const ReceivedCommand& received) {
    const RoverCommands& command = received.commands;
    if (millis() - received.receivedAt >= LINK_TIMEOUT || !validCommands(command)) {
        if (controlMode == ControlMode::Auto) autoBlocked = true;
        stopAll();
        waitingForNeutral = true;
        linkActive = false;
        Serial.println("Invalid or stale command - stopped");
        return;
    }

    lastPacketTime = received.receivedAt;
    linkActive = true;
    if (command.mode != ControlMode::Auto) autoBlocked = false;

    if (command.mode != controlMode) {
        stopAll();
        controlMode = command.mode;
        waitingForNeutral = true;
        Serial.printf("%s MODE\n", modeName(controlMode));
        if (controlMode == ControlMode::Arm && !driveModeSeen) {
            Serial.println("Select driving mode and center joystick first");
        }
    }

    if (!command.ready) {
        if (autoActive) autoBlocked = true;
        stopAll();
        waitingForNeutral = true;
        return;
    }

    if (waitingForNeutral) {
        if (isNeutral(command)) {
            // First deliberate ARM-mode selection enables the servos at
            // calibrated start positions. Later selections retain position.
            if (controlMode == ControlMode::Arm) {
                if (!armReady || !driveModeSeen) {
                    return;
                }
                Arm::enable();
            } else if (controlMode == ControlMode::Drive) {
                driveModeSeen = true;
            } else {
                // No autonomous movement after reboot or a fault without an
                // explicit mode change and a previously accepted neutral DRIVE.
                if (autoBlocked || !driveModeSeen) return;
                autoActive = true;
                autoNeedsUpdate = true;
                Serial.println("AUTO enabled");
            }
            waitingForNeutral = false;
            Serial.println("Controls ready");
        }
        return;
    }

    if (controlMode == ControlMode::Drive) {
        Motors::drive(command.motors.left, command.motors.right);
    } else if (controlMode == ControlMode::Arm) {
        processArmCommands(command.arm);
    } else {
        // Autonomous motor commands are generated by updateAutonomous().
        return;
    }

    Serial.printf("%s | L:%d R:%d | ARM:%d CLAW:%d\n",
        modeName(controlMode),
        command.motors.left, command.motors.right,
        command.arm.arm, command.arm.claw);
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
            autoBlocked = true;
            stopAll();
            joystickMode = false;
            waitingForNeutral = true;
            linkActive = false;
            Serial.println("STOP! Local controls enabled");
            break;
        case 'j':
            autoBlocked = true;
            stopAll();
            joystickMode = true;
            waitingForNeutral = true;
            linkActive = false;
            if (commandQueue != nullptr) {
                xQueueReset(commandQueue);
            }
            Serial.println("Joystick controls enabled - center joystick");
            break;
        case 'p':
            if (armReady) Arm::park();
            break;
        case 'c':
            if (armReady) Arm::resetClaw();
            break;
        case 'i':
            if (armReady) Arm::moveArm(LOCAL_ARM_STEP);
            break;
        case 'k':
            if (armReady) Arm::moveArm(-LOCAL_ARM_STEP);
            break;
        case 'l':
            if (armReady) Arm::moveClaw(LOCAL_ARM_STEP);
            break;
        case 'u': // 'j' is already reserved for switching to joystick mode.
            if (armReady) Arm::moveClaw(-LOCAL_ARM_STEP);
            break;
        case 'v': {
            Sensors::Distances d = Sensors::getDistances();
            Serial.printf("SENSORS L:%.1f cm (%s) R:%.1f cm (%s)\n",
                d.left.cm, Sensors::fresh(d.left) ? "OK" : "INVALID",
                d.right.cm, Sensors::fresh(d.right) ? "OK" : "INVALID");
            break;
        }
        case '\r':
        case '\n':
            break;
        default:
            Serial.println("Invalid command.");
            break;
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, LOW);

    Motors::begin();
    Sensors::begin();
    armReady = Arm::begin();
    Serial.println(armReady ? "Arm initialized (outputs disabled)" : "Arm initialization failed; driving only");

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

    commandQueue = xQueueCreate(1, sizeof(ReceivedCommand));
    if (commandQueue == nullptr) {
        Serial.println("Queue creation failed!");
        return;
    }

    if (esp_now_register_recv_cb(onReceive) != ESP_OK) {
        Serial.println("Receive registration failed!");
        return;
    }
    Serial.println("Rover initialized! Waiting for neutral joystick");
}

void updateBuzzer() {
    static bool wasReversing = false;
    static bool sounding = false;
    static unsigned long changedAt = 0;
    unsigned long now = millis();
    if (!Motors::reversing) {
        if (sounding) digitalWrite(BUZZER_PIN, LOW);
        sounding = false;
        wasReversing = false;
        return;
    }
    if (!wasReversing) {
        wasReversing = true;
        sounding = true;
        changedAt = now;
        digitalWrite(BUZZER_PIN, HIGH);
        return;
    }
    if (now - changedAt >= (sounding ? BUZZ_ON : BUZZ_OFF)) {
        sounding = !sounding;
        changedAt = now;
        digitalWrite(BUZZER_PIN, sounding ? HIGH : LOW);
    }
}

void loop() {
    if (Serial.available() > 0) {
        char command = Serial.read();
        if (!joystickMode || command == 'x' || command == 'j' || command == 'v') {
            processCommand(command);
        }
    }

    // Independent watchdog, including when the drivetrain is stationary.
    if (joystickMode && linkActive && millis() - lastPacketTime >= LINK_TIMEOUT) {
        if (controlMode == ControlMode::Auto) autoBlocked = true;
        stopAll();
        waitingForNeutral = true;
        linkActive = false;
        Serial.println("Wireless timeout - stopped; center joystick to resume");
    }

    if (!joystickMode && movement && millis() - startTime >= MOVEMENT_DURATION) {
        Motors::stop();
        movement = false;
    }

    ReceivedCommand received{};
    if (commandQueue != nullptr && xQueueReceive(commandQueue, &received, 0) == pdTRUE) {
        if (joystickMode) {
            processRoverCommands(received);
        }
    }

    Sensors::update();
    updateAutonomous();
    updateBuzzer();

    if (armReady) {
        Arm::update();
    }
}
