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
            if (len > 256) return;
            DeserializationError err = deserializeJson(doc, (char *)data, len);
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
                Serial.printf("Recieved Move-> Time: %.1d | Pitch: %.1d | Roll: %.1d | Yaw: %.1d\n", time, pitch, roll, yaw);
                sendMoveJointCommand(pitch, roll, yaw, time);
            } else {
                int16_t pitch = doc["pitch"];
                int16_t roll = doc["roll"];
                int16_t yaw = doc["yaw"];

                Serial.printf("Recieved Speed->  Pitch: %.1d | Roll: %.1d | Yaw: %.1d\n", pitch, roll, yaw);
                sendMoveSpeedCommand(pitch, roll, yaw);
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

void cleanupWebSockets(){
    ws.cleanupClients();
}

void sendGimbalJointPosition(float pitch, float roll, float yaw) {
    // Serial.print("sedning joitnts");

    if (ws.count() == 0){
        // Serial.println("no client to send position!");
        return;
    }

    JsonDocument doc;
    doc["pitch"] = pitch;
    doc["roll"] = roll;
    doc["yaw"] = yaw;

    char jsonBuffer[128] = {0}; 
    size_t len = serializeJson(doc, jsonBuffer);
    if (len > 0) {
        ws.textAll(jsonBuffer, len);
    }
}

void sendGimbalAttitudePosition(float pitch, float roll, float yaw) {
    // Serial.print("sedning attitdes");

    if (ws.count() == 0){
        // Serial.println("no client to send position!");
        return;
    }

    JsonDocument doc;
    doc["att_pitch"] = pitch;
    doc["att_roll"] = roll;
    doc["att_yaw"] = yaw;

    char jsonBuffer[128] = {0};
    size_t len = serializeJson(doc, jsonBuffer);
    if (len > 0) {
        ws.textAll(jsonBuffer, len);
    }    
}

void sendGimbalTelemetry(float pitch, float roll, float yaw, float att_pitch, float att_roll, float att_yaw, bool send_joints, bool send_att) {
    if (ws.count() == 0) return;

    JsonDocument doc;
    
    if (send_joints) {
        doc["pitch"] = pitch;
        doc["roll"] = roll;
        doc["yaw"] = yaw;
    }
    if (send_att) {
        doc["att_pitch"] = att_pitch;
        doc["att_roll"] = att_roll;
        doc["att_yaw"] = att_yaw;
    }

    char jsonBuffer[256] = {0}; 
    size_t len = serializeJson(doc, jsonBuffer);
    if (len > 0) {
        ws.textAll(jsonBuffer, len);
    }
}