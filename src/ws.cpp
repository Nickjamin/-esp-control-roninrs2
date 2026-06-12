#include "ws.h"
#include "gimbal.h"

#include <AsyncTCP.h>
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>

const char *ssid = "Paid Wifi";
const char *password = "12345123";

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");
AsyncEventSource events("/events");

void onRequest(AsyncWebServerRequest *request){
    request->send(404);
}

void onEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len) {
    if (type == WS_EVT_CONNECT) {
        Serial.printf("Websocket client #%u connected from %s\n", client->id(), client->remoteIP().toString().c_str());
    } else if (type == WS_EVT_DISCONNECT) {
        Serial.printf("Webscket client #%u disconnected\n", client->id());
    } else if (type == WS_EVT_DATA) {
        AwsFrameInfo *info = (AwsFrameInfo *)arg;

        if (info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT) {
            JsonDocument doc;

            DeserializationError err = deserializeJson(doc, (char *)data);
            if (err) {
                Serial.print(F("deserializeJson() failed: "));
                Serial.println(err.f_str());
                return;
            }
            if (doc["action"]) {
                const char *action = doc["action"];
                if (strcmp(action, "recenter") == 0){
                    sendRecenterCommand();
                } else if (strcmp(action, "calibrate") == 0) {
                    sendAutoCalibrationCommand();
                } else if (strcmp(action, "test") == 0) {
                    sendTestPacket();
                }
            } else if (doc["time"]){
                float time = doc["time"];
                float pitch = doc["pitch"];
                float roll = doc["roll"];
                float yaw = doc["yaw"];

                Serial.printf("Recieved -> Time: %.1f | Pitch: %.1f | Roll: %.1f | Yaw: %.1f\n", time, pitch, roll, yaw);
                SendMoveJointCommand(pitch, roll, yaw, time);
            } else {
                float pitch = doc["pitch"];
                float roll = doc["roll"];
                float yaw = doc["yaw"];

                Serial.printf("Recieved Speed->  Pitch: %.1f | Roll: %.1f | Yaw: %.1f\n", time, pitch, roll, yaw);
                sendMoveSpeedCommand(pitch, roll, yaw);
            }
        }
    }
}

void initWebServer() {
    WiFi.mode(WIFI_AP);

    WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info)
                 {
        Serial.print("Device connected with MAC address: ");
        for(int i = 0; i < 6; i++){
            Serial.printf("%02X", info.wifi_ap_staconnected.mac[i]);
            if(i < 5) Serial.print(":");
        }   
        Serial.println(); }, ARDUINO_EVENT_WIFI_AP_STACONNECTED);

    WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info)
                 {
        Serial.print("Device disconnected with MAC address: ");
        for(int i = 0; i < 6; i++){
            Serial.printf("%02X", info.wifi_ap_stadisconnected.mac[i]);
            if(i < 5) Serial.print(":");
        }   
        Serial.println(); }, ARDUINO_EVENT_WIFI_AP_STADISCONNECTED);

    if (!WiFi.softAP(ssid, password)){
        Serial.println("Failed to start AP");
        return;
    }
    Serial.printf("WiFi AP started, SSID: %s, IP: ", ssid);
    Serial.println(WiFi.softAPIP());

    if (!LittleFS.begin()) {
        Serial.println("LittleFS failed mounting");
    } else {
        Serial.println("LittleFS mounted");
    }

    // Attach WebSocket and EventSource
    ws.onEvent(onEvent);
    server.addHandler(&ws);
    server.addHandler(&events);

    server.on("/heap", HTTP_GET, [](AsyncWebServerRequest *request)
              { request->send(200, "text/plain", String(ESP.getFreeHeap())); });

    server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");

    server.onNotFound(onRequest);

    server.begin();
    Serial.println("Server Started");
}

void sendGimbalPosition(float pitch, float roll, float yaw) {
    JsonDocument doc;
    doc["pitch"] = pitch;
    doc["roll"] = roll;
    doc["yaw"] = yaw;

    char jsonBuffer[128];
    serializeJson(doc, jsonBuffer);
    ws.textAll(jsonBuffer);
}

// void handleNetworkLoop() {
//     static unsigned long lastUpdate = 0;
//     if (millis() - lastUpdate > 1000) {
//         lastUpdate = millis();
//         char temp[128];
//         sprintf(temp, "Seconds since boot: %lu", millis() / 1000);
//         events.send(temp, "time");
//     }
// }
