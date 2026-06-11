#pragma once
#include <Arduino.h>

#define CAN_TX 4
#define CAN_RX 5

void initGimbal();
void readDjiResponse();

void requestGimbalJointAngles();
void sendRecenterCommand();
void sendAutoCalibrationCommand();
void sendMovetoPositionCommand(float pitch, float roll, float yaw, float time_sec);

void sendTestPacket();

void handleGimbalPolling();

void sendDjiFrame(uint8_t *buffer, uint16_t length);