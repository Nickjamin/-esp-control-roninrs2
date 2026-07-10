#include "imu.h"

#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

Adafruit_MPU6050 mpu;

ImuData imuData;
SemaphoreHandle_t imuMutex = NULL;



void initIMU(){
    Wire.begin(SDA_pin,SCL_pin);
    if (!mpu.begin()) {
        Serial.println("MPU6050 not detected");
        while(1);
    }

    // can be adjusted later
    mpu.setAccelerometerRange(MPU6050_RANGE_4_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_184_HZ);
    
    Serial.println("MPU6050 ready");
}

// int counter = 0;

void readIMU(){
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    if (xSemaphoreTake(imuMutex, (TickType_t) 1) == pdTRUE) {
        imuData.ax = (int16_t)a.acceleration.x;
        imuData.ay = (int16_t)a.acceleration.y;
        imuData.az = (int16_t)a.acceleration.z;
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