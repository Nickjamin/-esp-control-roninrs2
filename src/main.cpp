#include <Arduino.h>
#include "ws.h"
#include "gimbal.h"

void setup(){
  Serial.begin(115200);
  while (!Serial) continue;

  initWebServer();
  initGimbal();

  delay(1000);

  sendTestPacket();
}

void loop(){
  
  handleNetworkLoop();
  handleGimbalPolling();

  readDjiResponse();

}