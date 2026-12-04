#include "settings.hpp"
#include "PIDlib.cpp"
#include "BNO055Controller.hpp"
#include "DRV8835Controller.hpp"

PendrumSettings pendrumSettings;

PID pid(1.0, 0.1, 0.01, true);
BNO055Controller bno(pendrumSettings.sdaPin, pendrumSettings.sclPin, pendrumSettings.bnoAddress);

DRV8835Controller drive(pendrumSettings.motorIn1Pin, pendrumSettings.motorIn2Pin);


Quaternion<double> referenceQuaternion;
bool referenceReady = false;
double previousWrappedAngle = 0.0;
double angleY = 0.0;
constexpr uint32_t serialIntervalMs = 100;
uint32_t lastSerialMs = 0;
uint32_t lastHeartbeatMs = 0;
constexpr uint32_t referenceRetryIntervalMs = 1000;
uint32_t lastReferenceAttemptMs = 0;

float target = 0;

bool setupTargetAngle()
{
    if (!bno.TryUpdateQuaternion())
    {
        return false;
    }
    referenceQuaternion = bno.getQuaternion();
    previousWrappedAngle = 0.0;
    angleY = 0.0;
    target = 0;
    referenceReady = true;
    pid.reset();
    return true;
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

    Serial.println("pendrum boot");
    Serial.println("BNO055 setup: begin");
    bno.Setup();
    Serial.println("BNO055 setup: done");

    Serial.println("Motor setup: begin");
    drive.setUp();
    Serial.println("Motor setup: done");

    Serial.println("Reference angle: begin");
    delay(1000);
    if (setupTargetAngle())
    {
        Serial.println("Reference angle: done");
    }
    else
    {
        drive.setSpeed(0.0f);
        Serial.println("Reference angle failed. Motor stopped; retrying every 1 second.");
    }
    lastReferenceAttemptMs = millis();
    Serial.println("Entering loop");
}

void loop()
{
    const uint32_t heartbeatMs = millis();
    if (lastHeartbeatMs == 0 || heartbeatMs - lastHeartbeatMs >= 1000)
    {
        lastHeartbeatMs = heartbeatMs;
        Serial.printf("loop alive: %lu ms\n", static_cast<unsigned long>(heartbeatMs));
    }

    if (!referenceReady)
    {
        drive.setSpeed(0.0f);
        if (millis() - lastReferenceAttemptMs >= referenceRetryIntervalMs)
        {
            if (setupTargetAngle())
            {
                Serial.println("Reference angle: done. Control enabled.");
            }
            else
            {
                Serial.println("Reference angle retry failed. Motor remains stopped.");
            }
            lastReferenceAttemptMs = millis();
        }
    }

    // 登録済みの基準姿勢は通常の読み取り失敗では取り直さない。
    // 短絡評価により、取得失敗時は角度・PIDの状態を更新しない。
    const bool sampleValid = referenceReady && bno.TryUpdateQuaternion();
    const bool angleValid = sampleValid && updateAngleY();
    if (!angleValid)
    {
        drive.setSpeed(0.0f);
    }
    else
    {
        drive.setSpeed(pid.calculate(target - angleY));
    }

    const uint32_t nowMs = millis();
    if (nowMs - lastSerialMs >= serialIntervalMs)
    {
        lastSerialMs = nowMs;
        if (angleValid)
        {
            Serial.printf("time_ms=%lu, angleY=%.2f deg\n",
                          static_cast<unsigned long>(nowMs), angleY);
        }
        else if (!referenceReady)
        {
            Serial.printf("time_ms=%lu, Reference unavailable. Motor stopped; waiting for retry.\n",
                          static_cast<unsigned long>(nowMs));
        }
        else if (!sampleValid)
        {
            Serial.printf("time_ms=%lu, Quaternion read failed. Motor stopped.\n",
                          static_cast<unsigned long>(nowMs));
        }
        else
        {
            Serial.printf("time_ms=%lu, Invalid quaternion for Y-axis angle.\n",
                          static_cast<unsigned long>(nowMs));
        }
    }

    delay(10); // Small delay to allow for sensor update and motor response
}
