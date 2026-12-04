#include "settings.hpp"
#include "PIDlib.cpp"
#include "BNO055Controller.hpp"
#include "DRV8835Controller.hpp"

PendrumSettings pendrumSettings;

PID pid(1.0, 0.1, 0.01, true);
BNO055Controller bno(pendrumSettings.sdaPin, pendrumSettings.sclPin, pendrumSettings.bnoAddress);

DRV8835Controller drive(pendrumSettings.motorIn1Pin, pendrumSettings.motorIn2Pin);


float gyroX = 0.0f;
uint32_t preUs = 0;

float target = 0;

void setupTargetAngle()
{
    delay(1000);
    target = 0;
}

void setup()
{
    Serial.begin(115200);
    delay(1000);

    bno.Setup();

    drive.setUp();

    setupTargetAngle();
}

void loop()
{
    bno.Update(true, true);

    drive.setSpeed(pid.calculate(target - bno.getEuler().x));
}
