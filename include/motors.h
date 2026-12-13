#pragma once


namespace Motors {
    void begin();
    void drive(int leftCommand, int rightCommand);
    void stop();
    extern bool reversing;
}
