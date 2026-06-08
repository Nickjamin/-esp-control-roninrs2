#include <Arduino.h>
#include "ws.h"

void setup(){
  Serial.begin(115200);
  while (!Serial) continue;

  initWebServer();
}

void loop(){
  
  handleNetworkLoop();

}