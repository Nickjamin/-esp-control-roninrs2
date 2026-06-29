#pragma once
#include <Arduino.h>

#define CAN_TX 5
#define CAN_RX 4

void initGimbal();
void readDjiResponse();

void requestGimbalJointAngles();
void sendRecenterCommand();
void sendAutoCalibrationCommand();
void sendMoveJointCommand(int16_t pitch, int16_t roll, int16_t yaw, uint8_t time_sec);
void sendMoveSpeedCommand(int16_t pitch_speed, int16_t roll_speed, int16_t yaw_speed);

void sendTestPacket();

void handleGimbalPolling();

void sendDjiFrame(uint8_t *buffer, uint16_t length);