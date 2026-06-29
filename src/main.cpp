#include <Arduino.h>
#include "gimbal.h"
#include "ap.h"
#include "ws.h"
#include "tcp.h"
#include "udp.h"

TaskHandle_t ControlTaskHandle;
TaskHandle_t WebTaskHandle;

// ------------------------- Control Setup -----------------------------------
#pragma pack(push, 1) 
struct GimbalCommand {
    uint8_t start_byte;
    uint8_t cmd_id;
    int16_t pitch;
    int16_t roll;
    int16_t yaw;
    uint8_t time;
    uint8_t checksum;
};
#pragma pack(pop)

GimbalCommand incomingCmd;

void processData(uint8_t* buffer) {
    uint8_t calculated_checksum = 0;
    for (int i = 1; i < sizeof(GimbalCommand) - 1; i++) {
        calculated_checksum += buffer[i];
    }

    if (calculated_checksum != buffer[sizeof(GimbalCommand) - 1]) {
        Serial.println("Serial Warning: Checksum failed.");
        return; 
    }

    memcpy(&incomingCmd, buffer, sizeof(GimbalCommand)); 

    switch (incomingCmd.cmd_id) {
        case 1: sendAutoCalibrationCommand(); break;
        case 2: sendRecenterCommand(); break;
        case 3: sendTestPacket(); break;
        case 4: sendMoveSpeedCommand(incomingCmd.pitch, incomingCmd.roll, incomingCmd.yaw); break;
        case 5: sendMoveJointCommand(incomingCmd.pitch, incomingCmd.roll, incomingCmd.yaw, incomingCmd.time); break;
        default: break;
    }
}
// ---------------------------------------------------------------------------

void controlLoopTask(void * parameter){
  for(;;){
    
    // add serial.cpp or something like that for this
    if (Serial1.available() >= sizeof(GimbalCommand)) {
      if (Serial1.peek() == 0xFF) {
          uint8_t buffer[sizeof(GimbalCommand)];
          Serial1.readBytes(buffer, sizeof(GimbalCommand));
          processData(buffer); // Sends to CAN bus
      } else {
          Serial1.read(); // Burn misaligned byte
      }
    }
    vTaskDelay(1 / portTICK_PERIOD_MS);

  }
}

void telemetryTask(void * parameter){
  for(;;){
    handleGimbalPolling();
    readDjiResponse();
    handleTCP();
    handleUDP();
    vTaskDelay(1 / portTICK_PERIOD_MS);
  }
}

void setup(){
  Serial.begin(115200);
  while (!Serial) continue;

  Serial1.begin(921600);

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

