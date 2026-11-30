#pragma once

#include <Arduino.h>

// Controls one DC motor through a DRV8835 bridge in IN/IN mode (MODE = LOW).
class DRV8835Controller
{
private:
    uint8_t in1Pin;
    uint8_t in2Pin;
    bool isReversed;

public:
    DRV8835Controller(uint8_t in1Pin, uint8_t in2Pin, bool isReversed = false)
        : in1Pin(in1Pin), in2Pin(in2Pin), isReversed(isReversed)
    {
    }

    void setUp();
    void setSpeed(float speed); // [-1, 1], zero applies the brake.
};
