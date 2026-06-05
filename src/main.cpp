#include <Arduino.h>
#if defined(ESP32) || defined(LIBRETINY)
#include <AsyncTCP.h>
#include <WiFi.h>
#elif defined(ESP8266)
#include <ESP8266WiFi.h>
#include <ESPAsyncTCP.h>
#elif defined(TARGET_RP2040) || defined(TARGET_RP2350) || defined(PICO_RP2040) || defined(PICO_RP2350)
#include <RPAsyncTCP.h>
#include <WiFi.h>
#endif

#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>

AsyncWebServer server(80);
AsyncWebSocket ws("/ws"); // access at ws://[esp ip]/ws
AsyncEventSource events("/events"); // event source (Server-Sent events)

const char* ssid = "Paid WiFi";
const char* password = "12345123";
const int channel = 1;

int tmpCounter = 0

//flag to use from web update to reboot the ESP
bool shouldReboot = false;

void onRequest(AsyncWebServerRequest *request){
  //Handle Unknown Request
  request->send(404);
}

void onBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total){
  //Handle body
}

void onUpload(AsyncWebServerRequest *request, String filename, size_t index, uint8_t *data, size_t len, bool final){
  //Handle upload
}

void onEvent(AsyncWebSocket * server, AsyncWebSocketClient * client, AwsEventType type, void * arg, uint8_t *data, size_t len){
  if(type == WS_EVT_CONNECT){
    // Triggered when the webpage connects
    Serial.printf("WebSocket client #%u connected from %s\n", client->id(), client->remoteIP().toString().c_str());
    
  } else if(type == WS_EVT_DISCONNECT){
    // Triggered when the webpage is closed/refreshed
    Serial.printf("WebSocket client #%u disconnected\n", client->id());
    
  } else if(type == WS_EVT_DATA){
    // Triggered when we receive data
    AwsFrameInfo *info = (AwsFrameInfo*)arg;
    
    // We only care about complete text messages (JSON)
    if(info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT){
      
      // Null-terminate the raw data so it can be treated as a standard string
      data[len] = 0; 
      
      // Create a JSON document (ArduinoJson v7 syntax)
      JsonDocument doc; 
      
      // Attempt to parse the incoming string
      DeserializationError error = deserializeJson(doc, (char*)data);

      if (error) {
        Serial.print("JSON Parsing failed: ");
        Serial.println(error.c_str());
        return;
      }

      // Extract the variables! 
      // The "| 0.0" sets a default value just in case a variable is missing
      float speed = doc["speed"] | 0.0;
      float pitch = doc["pitch"] | 0.0;
      float roll  = doc["roll"]  | 0.0;
      float yaw   = doc["yaw"]   | 0.0;

      // Print them out to the Serial Monitor to verify it's working
      Serial.printf("Received -> Speed: %.2f | Pitch: %.2f | Roll: %.2f | Yaw: %.2f\n", speed, pitch, roll, yaw);

      // ---------------------------------------------------------
      // TODO: Add your hardware control logic here!
      // Example: updateGimbalMotors(speed, pitch, roll, yaw);
      // ---------------------------------------------------------
    }
  }
}

void setup(){
  Serial.begin(115200);
  WiFi.mode(WIFI_AP);

  // Log when a device connects to the ESP's AP
  WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info){
    Serial.print("Device Connected! MAC Address: ");
    for(int i = 0; i < 6; i++){
      Serial.printf("%02X", info.wifi_ap_staconnected.mac[i]);
      if(i < 5) Serial.print(":");
    }
    Serial.println();
  }, ARDUINO_EVENT_WIFI_AP_STACONNECTED);

  // Log when a device disconnects from the ESP's AP
  WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info){
    Serial.println("Device Disconnected.");
  }, ARDUINO_EVENT_WIFI_AP_STADISCONNECTED);

  if (!WiFi.softAP(ssid, password)){
    Serial.println("Failed to start AP");
    return;
  }
  Serial.println("Access Point Started!");
  Serial.print("Connect your device to Wi-Fi: ");
  Serial.println(ssid);
  Serial.print("Then open a browser to: http://");
  Serial.println(WiFi.softAPIP());
  
  if (!LittleFS.begin()){
    Serial.println("LittleFS failed mounting"); 
  } else {
    Serial.println("LittleFS mounted");
  }

  // attach AsyncWebSocket
  ws.onEvent(onEvent);
  server.addHandler(&ws);

  // attach AsyncEventSource
  server.addHandler(&events);

  // respond to GET requests on URL /heap
  server.on("/heap", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(200, "text/plain", String(ESP.getFreeHeap()));
  });

  // upload a file to /upload
  server.on("/upload", HTTP_POST, [](AsyncWebServerRequest *request){
    request->send(200);
  }, onUpload);

  // send a file when /index is requested (LittleFS example)
  server.on("/index", HTTP_ALL, [](AsyncWebServerRequest *request){
    request->send(LittleFS, "/index.html");
  });

  // attach filesystem root at URL /fs (LittleFS example)
  server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");

  // Catch-All Handlers
  // Any request that can not find a Handler that canHandle it
  // ends in the callbacks below.
  server.onNotFound(onRequest);
  server.onFileUpload(onUpload);
  server.onRequestBody(onBody);

  server.begin();
  Serial.println("Server Started");
}

void loop(){
  if(shouldReboot){
    Serial.println("Rebooting...");
    delay(100);
    ESP.restart();
  }
  static unsigned long lastUpdate = 0;
  if (millis() - lastUpdate > 1000) {
    lastUpdate = millis();
    static char temp[128];
    sprintf(temp, "Seconds since boot: %u", millis()/1000);
    events.send(temp, "time");
  }

  if (tmpCounter++ == 1000){
      //send json message with new numbers
    tmpCounter=0;
  }

}