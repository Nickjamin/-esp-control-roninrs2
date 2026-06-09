#pragma once
#include <Arduino.h>

#define CAN_TX 4 
#define CAN_RX 5

void initGimbal();
void readDjiResponse();

void requestGimbalJointAngles();
void sendRecenterCommand();
void sendAutoCalibrationCommand();

void sendTestPacket();