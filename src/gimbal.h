#pragma once
#include <Arduino.h>
#include <freertos/semphr.h>

struct GimbalTelemetry {
    int16_t pitch, roll, yaw;
    int16_t att_pitch, att_roll, att_yaw;
    bool joints_updated;
    bool att_updated;
};

extern GimbalTelemetry currentTelemetry;
extern SemaphoreHandle_t telemetryMutex;

#define CAN_TX 5
#define CAN_RX 4

void initGimbal();
void readDjiResponse();

void startParameterPush();
void stopParameterPush();

void requestGimbalJointAngles();
void requestGimbalAttitudeAngle();

void sendRecenterCommand();
void sendAutoCalibrationCommand();
void sendMoveJointCommand(int16_t pitch, int16_t roll, int16_t yaw, uint8_t time_sec);
void sendMoveSpeedCommand(int16_t pitch_speed, int16_t roll_speed, int16_t yaw_speed);

void sendTestPacket();
