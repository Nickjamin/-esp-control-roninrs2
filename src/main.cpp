#include <Arduino.h>
#include "gimbal.h"
#include "ap.h"
#include "ws.h"
#include "tcp.h"
#include "udp.h"
#include "usb.h"

TaskHandle_t ControlTaskHandle;
TaskHandle_t WebTaskHandle;


const TickType_t xPollFrequency = 1 / portTICK_PERIOD_MS; // 1ms for control loop cycle

void controlLoopTask(void * parameter){

  TickType_t xLastWakeTime = xTaskGetTickCount();

  for(;;){
    handleUSB();

    readDjiResponse();

    requestGimbalJointAngles();

    vTaskDelayUntil(&xLastWakeTime, xPollFrequency);
  }
}

void telemetryTask(void * parameter){
  for(;;){
    handleTCP();
    handleUDP();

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

  xTaskCreatePinnedToCore(controlLoopTask, "Control", 10000, NULL, 2, &ControlTaskHandle, 1);

  xTaskCreatePinnedToCore(telemetryTask, "Telemetry", 10000, NULL, 1, &WebTaskHandle, 0);
}

void loop(){
  vTaskDelay(1000 / portTICK_PERIOD_MS);
}

