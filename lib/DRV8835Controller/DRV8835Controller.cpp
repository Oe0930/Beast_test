#include "DRV8835Controller.hpp"

#include <cmath>

void DRV8835Controller::setUp()
{
    pinMode(in1Pin, OUTPUT);
    pinMode(in2Pin, OUTPUT);
    setSpeed(0.0f);
}

void DRV8835Controller::setSpeed(float speed)
{
    constexpr int maxDuty = 255;
    if (!std::isfinite(speed))
    {
        speed = 0.0f;
    }
    if (isReversed)
    {
        speed = -speed;
    }
    speed = constrain(speed, -1.0f, 1.0f);
    const int duty = static_cast<int>(std::abs(speed) * maxDuty);

    if (duty == 0)
    {
        analogWrite(in1Pin, maxDuty);
        analogWrite(in2Pin, maxDuty);
        return;
    }

    // Clear the inactive input before applying PWM to the selected input.
    const bool forward = speed > 0.0f;
    analogWrite(forward ? in2Pin : in1Pin, 0);
    analogWrite(forward ? in1Pin : in2Pin, duty);
}
