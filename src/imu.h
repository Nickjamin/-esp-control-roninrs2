#pragma once
#include <Arduino.h>
#include <freertos/semphr.h>

#define SDA_pin 8
#define SCL_pin 9

struct ImuData {
    uint32_t timestamp;
    int16_t ax;
    int16_t ay;
    int16_t az;
    int16_t gx;
    int16_t gy;
    int16_t gz;
};

extern bool imuAvailable;
extern ImuData imuData;
extern SemaphoreHandle_t imuMutex;

void initIMU();
void readIMU();
