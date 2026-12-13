#include <Arduino.h>
#include "sensors.h"

namespace {
    constexpr int LEFT_TRIG = 18;
    constexpr int LEFT_ECHO = 34;
    constexpr int RIGHT_TRIG = 19;
    constexpr int RIGHT_ECHO = 35;
    constexpr unsigned long PING_INTERVAL = 65; // ms between ANY two triggers
    constexpr unsigned long ECHO_TIMEOUT = 15000; // us; about 2.6 m
    constexpr unsigned long MAX_AGE = 220; // ms
    constexpr float MIN_CM = 2.0f;
    constexpr float MAX_CM = 250.0f;

    Sensors::Distances distances{};
    bool nextLeft = true;
    unsigned long lastPing = 0;

    Sensors::Reading measure(int trig, int echo) {
        digitalWrite(trig, LOW);
        delayMicroseconds(2);
        digitalWrite(trig, HIGH);
        delayMicroseconds(10);
        digitalWrite(trig, LOW);
        unsigned long duration = pulseIn(echo, HIGH, ECHO_TIMEOUT);
        float cm = duration * 0.0343f / 2.0f;
        return {cm, millis(), duration != 0 && cm >= MIN_CM && cm <= MAX_CM};
    }
}

namespace Sensors {
    void begin() {
        pinMode(LEFT_TRIG, OUTPUT);
        pinMode(RIGHT_TRIG, OUTPUT);
        digitalWrite(LEFT_TRIG, LOW);
        digitalWrite(RIGHT_TRIG, LOW);
        pinMode(LEFT_ECHO, INPUT);
        pinMode(RIGHT_ECHO, INPUT);
    }

    void update() {
        unsigned long now = millis();
        if (now - lastPing < PING_INTERVAL) return;
        lastPing = now;
        if (nextLeft) {
            distances.left = measure(LEFT_TRIG, LEFT_ECHO);
        } else {
            distances.right = measure(RIGHT_TRIG, RIGHT_ECHO);
            ++distances.pairNumber;
        }
        nextLeft = !nextLeft;
    }

    Distances getDistances() { return distances; }

    bool fresh(const Reading& reading) {
        return reading.valid && millis() - reading.measuredAt <= MAX_AGE;
    }
}
