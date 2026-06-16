#include "tcp.h"
#include "gimbal.h"

#include <WiFi.h>

WiFiServer tcpServer(5000);
WiFiClient activeClient;

// unsigned long lastCommandTime = 0;
// const unsigned long WATCHDOG_TIMEOUT_MS = 1000;

void parseTCPCommand( const char* cmd) {
    if (strcmp(cmd, "RECENTER") == 0){
        sendRecenterCommand();
    } else if (strcmp(cmd, "CALIBRATE") == 0) {
        sendAutoCalibrationCommand();
    } else if (strcmp(cmd, "TEST") == 0) {
        sendTestPacket();
    } else if (strncmp(cmd,"MOVE:",5) == 0) {
        float p,r,y,t;
        if (sscanf(cmd, "MOVE:%f,%f,%f,%f", &p, &r, &y, &t) == 4) {
            sendMoveJointCommand(p,r,y,t);
        } else {
            Serial.println("TCP Parse Error: Invlaid MOVE command format");
        }
        } else if (strncmp(cmd,"SPEED:",6) == 0){
        float p,r,y;
        if (sscanf(cmd, "SPEED:%f,%f,%f", &p, &r, &y) == 3) {
            sendMoveSpeedCommand(p,r,y);
        } else {
            Serial.println("TCP Parse Error: Invlaid SPEED command format");
        }
    } else {
        Serial.print("TCP Warning: command received -> ");
        Serial.println(cmd);
    }
     
}

void initTCP(){
    tcpServer.begin();
    Serial.println("TCP Server started on port 5000");
}

void handleTCP(){
    if (tcpServer.hasClient()){
        if(!activeClient || !activeClient.connected()){
            if (activeClient) activeClient.stop();
            activeClient = tcpServer.available();
            Serial.println("MATLAB connected via TCP");
        } else {
            WiFiClient rejectClient = tcpServer.available();
            rejectClient.stop();
            Serial.println("Rejected secondary TCP connectiont");
        }
    }

    if(activeClient && activeClient.connected()) {
        static char buffer[256];
        static int bufIndex = 0;

        if (activeClient.available()){
            char c = activeClient.read();

            if(c == '\n' || c == '\r') {
                if (bufIndex > 0) {
                    buffer[bufIndex] = '\0';
                    parseTCPCommand(buffer);
                    bufIndex = 0;
                }
            } else if (bufIndex < sizeof(buffer) -1) {
                buffer[bufIndex++] = c;
            }
        }
    }

    // 3. (Optional) Safety Watchdog 
    // If you are using SPEED commands, uncomment this so the gimbal stops 
    // moving if the Wi-Fi drops or MATLAB crashes.
    /*
    if (millis() - lastCommandTime > WATCHDOG_TIMEOUT_MS) {
        // If we haven't heard from MATLAB in 1 second, halt the gimbal
        sendMoveSpeedCommand(0.0, 0.0, 0.0);
        lastCommandTime = millis(); // Prevent spamming the CAN bus
    }
    */
}