#pragma once
#include <Arduino.h>

void initWebServer();
void sendGimbalPosition(float pitch, float roll, float yaw);
void handleNetworkLoop();
