#include <Arduino.h>
#include "gimbal.h"
#include "usb.h"
#include "imu.h"

#if ENABLE_NETWORK
#include "ap.h"
#include "ws.h"
#include "tcp.h"
#include "udp.h"
#endif


TaskHandle_t CanRxTaskHandle;
TaskHandle_t ControlTaskHandle;
TaskHandle_t FeedbackTaskHandle;

#if ENABLE_NETWORK
  TaskHandle_t WebTaskHandle;
#endif

const TickType_t xPollFrequency = 5 / portTICK_PERIOD_MS; // 5ms for control loop cycle

void canRxTask(void * parameter) {
  for(;;){
    readDjiResponse();
  }
}

void controlLoopTask(void * parameter){

  TickType_t xLastWakeTime = xTaskGetTickCount();


  #if ENABLE_NETWORK
    bool requestToggle = false;
  #endif

  for(;;){
    handleUSB();

    #if ENABLE_NETWORK
      if (requestToggle){
        requestGimbalJointAngles(); 
      } else {
        requestGimbalAttitudeAngle();
      }
      requestToggle = !requestToggle;
    #else
      requestGimbalAttitudeAngle();
    #endif


    vTaskDelayUntil(&xLastWakeTime, xPollFrequency);
  }
}

void feedbackTask(void * paramater){
  // get imu chip new data/add to imuData with timestamp
  TickType_t lastWake = xTaskGetTickCount();

  const TickType_t frequency = pdMS_TO_TICKS(5); //200Hz

  for (;;){
    readIMU();
    vTaskDelayUntil(&lastWake, frequency);
  }

}

#if ENABLE_NETWORK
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
#endif

void setup(){
  Serial.begin(115200);

  USBSerial.begin(1000000);

  initGimbal();
  initIMU();

  #if ENABLE_NETWORK
    initAP();
    initWebServer();
    initTCP();
    initUDP();
  #endif  

  telemetryMutex = xSemaphoreCreateMutex();
  imuMutex = xSemaphoreCreateMutex(); 

  xTaskCreatePinnedToCore(canRxTask, "CAN_RX", 10000, NULL, 3, &CanRxTaskHandle, 1);

  xTaskCreatePinnedToCore(controlLoopTask, "Control", 10000, NULL, 2, &ControlTaskHandle, 1);

  xTaskCreatePinnedToCore(feedbackTask, "Feedback", 10000, NULL, 1, &FeedbackTaskHandle, 0);

  #if ENABLE_NETWORK
    xTaskCreatePinnedToCore(telemetryTask, "Telemetry", 10000, NULL, 1, &WebTaskHandle, 0);
  #endif

  // startParameterPush();  // not used as it's to slow
}

void loop(){
  vTaskDelay(1000 / portTICK_PERIOD_MS);

}

