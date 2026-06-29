#include <Arduino.h>
#include "gimbal.h"
#include "ap.h"
#include "ws.h"
#include "tcp.h"


void setup(){
  Serial.begin(115200);
  while (!Serial) continue;

  initGimbal();
  initAP();
  initWebServer();
  initTCP();
  delay(1000);
}

void loop(){
  // readDjiResponse();
  // handleGimbalPolling();
  handleTCP();
}