#include <Arduino.h>
#include "gimbal.h"
#include "ap.h"
#include "ws.h"
#include "tcp.h"
#include "udp.h"
#include "usb.h"

TaskHandle_t CanRxTaskHandle;
TaskHandle_t ControlTaskHandle;
TaskHandle_t WebTaskHandle;

const TickType_t xPollFrequency = 5 / portTICK_PERIOD_MS; // 5ms for control loop cycle

void canRxTask(void * parameter) {
  for(;;){
    readDjiResponse();
  }
}

void controlLoopTask(void * parameter){

  TickType_t xLastWakeTime = xTaskGetTickCount();

  bool requestToggle = false;

  for(;;){
    handleUSB();

    if (requestToggle){
      requestGimbalJointAngles(); 
    } else {
      requestGimbalAttitudeAngle();
    }
    requestToggle = !requestToggle;

    vTaskDelayUntil(&xLastWakeTime, xPollFrequency);
  }
}

void telemetryTask(void * parameter){
  float local_pitch, local_roll, local_yaw;
  bool send_joints = false;
  float local_pitch_att, local_roll_att, local_yaw_att;
  bool send_attitudes = false;

  for(;;){
    handleTCP();
    handleUDP();

    if (xSemaphoreTake(telemetryMutex, (TickType_t) 10) == pdTRUE) {
      if (currentTelemetry.joints_updated) {
        local_pitch = currentTelemetry.pitch;
        local_roll = currentTelemetry.roll;
        local_yaw = currentTelemetry.yaw;
        send_joints = true;
        currentTelemetry.joints_updated = false;
      }
      if (currentTelemetry.att_updated) {
        local_pitch_att = currentTelemetry.att_pitch;
        local_roll_att = currentTelemetry.att_roll;
        local_yaw_att = currentTelemetry.att_yaw;
        send_attitudes = true;
        currentTelemetry.att_updated = false;
      }
      xSemaphoreGive(telemetryMutex);
    }

    if (send_joints || send_attitudes) {
        sendGimbalTelemetry(local_pitch, local_roll, local_yaw, 
                            local_pitch_att, local_roll_att, local_yaw_att, 
                            send_joints, send_attitudes);
        send_joints = false;
        send_attitudes = false;
    }
    
    vTaskDelay(50 / portTICK_PERIOD_MS);
  }
}

void setup(){
  Serial.begin(115200);
  // while (!Serial) continue;

  USBSerial.begin(1000000);
  // unsigned long start = millis();
  // while (!USBSerial && (millis() - start < 5000)) {
  //   // Wait up to 5 seconds for Serial to connect
  // }

  initGimbal();
  initAP();
  initWebServer();
  initTCP();
  initUDP();

  telemetryMutex = xSemaphoreCreateMutex();

  xTaskCreatePinnedToCore(canRxTask, "CAN_RX", 10000, NULL, 3, &CanRxTaskHandle, 1);

  xTaskCreatePinnedToCore(controlLoopTask, "Control", 10000, NULL, 2, &ControlTaskHandle, 1);

  xTaskCreatePinnedToCore(telemetryTask, "Telemetry", 10000, NULL, 1, &WebTaskHandle, 0);

  // startParameterPush();
}

void loop(){
  cleanupWebSockets();
  vTaskDelay(1000 / portTICK_PERIOD_MS);
}

