#include "imu.h"

#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

Adafruit_MPU6050 mpu;

ImuData imuData;
SemaphoreHandle_t imuMutex = NULL;
bool imuAvailable = false;

void initIMU(){
    Wire.begin(SDA_pin,SCL_pin);

    // A few retries with a short delay - some MPU6050 boards aren't ready to
    // ACK on I2C the instant power comes up, so a single immediate begin()
    // can fail even when the sensor is physically present and wired correctly.
    for (int attempt = 0; attempt < 3 && !imuAvailable; attempt++) {
        imuAvailable = mpu.begin();
        if (!imuAvailable) {
            delay(200);
        }
    }

    if (!imuAvailable) {
        Serial.println("MPU6050 not detected after 3 attempts - continuing without IMU");
        return;
    }

    // can be adjusted later
    mpu.setAccelerometerRange(MPU6050_RANGE_4_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_184_HZ);
    
    Serial.println("MPU6050 ready");
}

// int counter = 0;

void readIMU(){
    if (!imuAvailable) {
        return;
    }

    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    if (xSemaphoreTake(imuMutex, (TickType_t) 1) == pdTRUE) {
        imuData.ax = (int16_t)(a.acceleration.x * 10.0);
        imuData.ay = (int16_t)(a.acceleration.y * 10.0);
        imuData.az = (int16_t)(a.acceleration.z * 10.0);
        imuData.gx = (int16_t)(g.gyro.x * 57.2958 * 10.0);
        imuData.gy = (int16_t)(g.gyro.y * 57.2958 * 10.0);
        imuData.gz = (int16_t)(g.gyro.z * 57.2958 * -10.0);
        imuData.timestamp = micros();
        xSemaphoreGive(imuMutex);
    }

    // if (counter++ >= 100){
    //     Serial.printf("Acc: x: %d y: %d z: %d \tx: %d y: %d z: %d\n", imuData.ax, imuData.ay, imuData.az, imuData.gx, imuData.gy, imuData.gz);
    //     // Serial.printf("Gyro: x: %d y: %d z: %d\n", imuData.gx, imuData.gy, imuData.gz);
    //     counter = 0;
    // }
}