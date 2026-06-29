#include "ws.h"
#include "gimbal.h"

#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>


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
                int8_t time = doc["time"] ;
                int16_t pitch = doc["pitch"];
                int16_t roll = doc["roll"];
                int16_t yaw = doc["yaw"];

                Serial.printf("Recieved -> Time: %.1f | Pitch: %.1f | Roll: %.1f | Yaw: %.1f\n", time, pitch, roll, yaw);
                sendMoveJointCommand(pitch * 10, roll * 10, yaw * 10, time * 10);
            } else {
                int16_t pitch = doc["pitch"];
                int16_t roll = doc["roll"];
                int16_t yaw = doc["yaw"];

                Serial.printf("Recieved Speed->  Pitch: %.1f | Roll: %.1f | Yaw: %.1f\n", pitch, roll, yaw);
                sendMoveSpeedCommand(pitch * 10, roll * 10, yaw * 10);
            }
        }
    }
}

void initWebServer() {    
    if (!LittleFS.begin()) {
        Serial.println("LittleFS failed mounting");
    } else {
        Serial.println("LittleFS mounted");
    }

    // Attach WebSocket and EventSource
    ws.onEvent(onEvent);
    server.addHandler(&ws);
    server.addHandler(&events);

    server.on("/heap", HTTP_GET, [](AsyncWebServerRequest *request) {
        request->send(200, "text/plain", String(ESP.getFreeHeap())); 
    });

    server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
    server.onNotFound(onRequest);

    server.begin();
    Serial.println("Server Started");
}

void sendGimbalPosition(float pitch, float roll, float yaw) {

    if (ws.count() == 0){
        // Serial.println("no client to send position!");
        return;
    }

    JsonDocument doc;
    doc["pitch"] = pitch;
    doc["roll"] = roll;
    doc["yaw"] = yaw;

    char jsonBuffer[128];
    serializeJson(doc, jsonBuffer);
    ws.textAll(jsonBuffer);
    
}