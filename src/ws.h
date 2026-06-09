#pragma once
#include <Arduino.h>

const char* ssid = "Paid Wifi";
const char* password = "12345123";

void initWebServer();
void sendGimbalPosition(float pitch, float roll, float yaw);
void handleNetworkLoop();
void handleGimbalPolling();
