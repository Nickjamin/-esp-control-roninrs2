#pragma once
#include <Arduino.h>

void initWebServer();
void cleanupWebSockets();
void sendGimbalJointPosition(float pitch, float roll, float yaw);
void sendGimbalAttitudePosition(float pitch, float roll, float yaw) ;
void sendGimbalTelemetry(float pitch, float roll, float yaw, float att_pitch, float att_roll, float att_yaw, bool send_joints, bool send_att);

