#include "settings.hpp"
#include "PIDlib.cpp"
#include "BNO055Controller.hpp"
#include "DRV8835Controller.hpp"

PendrumSettings pendrumSettings;

PID pid(1.0, 0.1, 0.01, true);
BNO055Controller bno(pendrumSettings.sdaPin, pendrumSettings.sclPin, pendrumSettings.bnoAddress);

DRV8835Controller drive(pendrumSettings.motorIn1Pin, pendrumSettings.motorIn2Pin);


Quaternion<double> referenceQuaternion;
double previousWrappedAngle = 0.0;
double angleY = 0.0;

float target = 0;

void setupTargetAngle()
{
    delay(1000);
    bno.Update(false, false, true, false, false);
    referenceQuaternion = bno.getQuaternion();
    previousWrappedAngle = 0.0;
    angleY = 0.0;
    target = 0;
}

bool updateAngleY()
{
    const Quaternion<double> q = bno.getQuaternion();
    // 基準姿勢の逆回転 * 現在姿勢。基準姿勢のY軸まわりの回転を取り出す。
    // 共通の正規化係数はatan2で相殺される。
    const double relativeW = referenceQuaternion.w * q.w
                           + referenceQuaternion.x * q.x
                           + referenceQuaternion.y * q.y
                           + referenceQuaternion.z * q.z;
    const double relativeY = referenceQuaternion.w * q.y
                           + referenceQuaternion.x * q.z
                           - referenceQuaternion.y * q.w
                           - referenceQuaternion.z * q.x;

    // Y軸以外へ180度倒れた姿勢などではY軸成分を一意に決められない。
    if (!isfinite(relativeW) || !isfinite(relativeY)
        || relativeW * relativeW + relativeY * relativeY < 1.0e-12)
    {
        return false;
    }

    double wrappedAngle = 2.0 * atan2(relativeY, relativeW) * 180.0 / PI;
    while (wrappedAngle > 180.0)
    {
        wrappedAngle -= 360.0;
    }
    while (wrappedAngle < -180.0)
    {
        wrappedAngle += 360.0;
    }

    double delta = wrappedAngle - previousWrappedAngle;
    if (delta > 180.0)
    {
        delta -= 360.0;
    }
    else if (delta < -180.0)
    {
        delta += 360.0;
    }
    angleY += delta;
    previousWrappedAngle = wrappedAngle;
    return true;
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
    bno.Update(false, false, true, false, false);

    if (!updateAngleY())
    {
        drive.setSpeed(0.0f);
        Serial.println("Invalid quaternion for Y-axis angle.");
        return;
    }

    Serial.printf("Quaternion angle Y: %.2f deg\n", angleY);
    drive.setSpeed(pid.calculate(target - angleY));
}
