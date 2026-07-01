#pragma once
#include <Arduino.h>

void initWebServer();
void cleanupWebSockets();
void sendGimbalJointPosition(float pitch, float roll, float yaw);
void sendGimbalAttitudePosition(float pitch, float roll, float yaw) ;
