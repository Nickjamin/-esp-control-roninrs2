#pragma once
#include <Arduino.h>

void initWebServer();
void sendGimbalJointPosition(float pitch, float roll, float yaw);
void sendGimbalAttitudePosition(float pitch, float roll, float yaw) ;
