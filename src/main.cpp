#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver(0x40);

const int JOY_PIN_X = 34;   // joystick X axis
const int JOY_PIN_Y = 35;   // joystick Y axis

const int SERVO0 = 0;       // servo channels on the PCA9685
const int SERVO1 = 1;
const int SERVO2 = 2;

// Pulse range for the servo (adjust if it buzzes at the ends)
const int SERVO_MIN = 150;  // pulse for 0 degrees
const int SERVO_MAX = 600;  // pulse for 180 degrees

// Joystick settings (ADC reads 0-4095)
const int LOW_LIMIT  = 1700;   // below this = pushed one way
const int HIGH_LIMIT = 2400;   // above this = pushed the other way

const int SAMPLES = 16;
const int MIN_CHANGE = 3;

// Speed: degrees moved every 20 ms. Smaller = slower.
const float STEP = 1;

// ---------- Y axis: position control ----------
struct smoothAxis {
    int channel;
    int pulseMin, pulseMax;
    float filtered;
    int lastPulse;
    smoothAxis(int ch, int pmin, int pmax)
        : channel(ch), pulseMin(pmin), pulseMax(pmax),
          filtered((pmin + pmax) / 2), lastPulse((pmin + pmax) / 2) {}
};

smoothAxis yAxis(SERVO0, SERVO_MIN, SERVO_MAX);

// ---------- X axis: step (speed) control ----------
struct stepAxis {
    int channel;
    float angle;
    float minAngle, maxAngle;
    stepAxis(int ch, float mn, float mx)
        : channel(ch), angle((mn + mx) / 2), minAngle(mn), maxAngle(mx) {}
};

stepAxis xServo1(SERVO1, 25, 170);
stepAxis xServo2(SERVO2, 0, 45);   // servo 2 can only move 45 degrees

int readAveraged(int pin) {
    long sum = 0;
    for (int i = 0; i < SAMPLES; i++) {
        sum = sum + analogRead(pin);
    }
    return sum / SAMPLES;
}

int joystickToPulse(int val, const smoothAxis &a) {
    int mid = (a.pulseMin + a.pulseMax) / 2;
    int pulse;
    if (val >= LOW_LIMIT && val <= HIGH_LIMIT) {
        pulse = mid;
    } else if (val < LOW_LIMIT) {
        pulse = map(val, 0, LOW_LIMIT, a.pulseMin, mid);
    } else {
        pulse = map(val, HIGH_LIMIT, 4095, mid, a.pulseMax);
    }
    return constrain(pulse, a.pulseMin, a.pulseMax);
}

void updateAxis(smoothAxis &axis, int joyValue) {
    int targetPulse = joystickToPulse(joyValue, axis);
    axis.filtered = axis.filtered * 0.8 + targetPulse * 0.2;
    int pulse = int(axis.filtered);

    if (abs(pulse - axis.lastPulse) >= MIN_CHANGE) {
        pwm.setPWM(axis.channel, 0, pulse);
        axis.lastPulse = pulse;
    }
}

void moveServo(int channel, float angle) {
    int pulse = map(angle, 0, 180, SERVO_MIN, SERVO_MAX);
    pwm.setPWM(channel, 0, pulse);
}

void updateStepAxis(stepAxis &a, int joyValue) {
    if (joyValue > HIGH_LIMIT) {
        a.angle += STEP;
    } else if (joyValue < LOW_LIMIT) {
        a.angle -= STEP;
    }
    a.angle = constrain(a.angle, a.minAngle, a.maxAngle);
    moveServo(a.channel, a.angle);
}

void setup() {
    Wire.begin(21, 22);
    pwm.begin();
    pwm.setPWMFreq(50);
    analogReadResolution(12);
}

void loop() {
    int joyX = readAveraged(JOY_PIN_X);
    int joyY = readAveraged(JOY_PIN_Y);

    updateAxis(yAxis, joyY);            // Y: position control
    updateStepAxis(xServo1, joyX);      // X: speed control
    updateStepAxis(xServo2, joyX);

    delay(25);
}