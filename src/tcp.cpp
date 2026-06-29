#include "tcp.h"
#include "gimbal.h"

#include <WiFi.h>

WiFiServer tcpServer(5000);
WiFiClient activeClient;

// cmd_id:
// 1 = CALIBRATE
// 2 = RECENTER
// 3 = TEST
// 4 = SPEED
// 5 = MOVE


#pragma pack(push, 1) 
struct GimbalCommandTCP {
    uint8_t start_byte;
    uint8_t cmd_id;
    int16_t pitch;
    int16_t roll;
    int16_t yaw;
    uint8_t time;
    uint8_t checksum;
};
#pragma pack(pop)

GimbalCommandTCP incomingTCPCmd;

// unsigned long lastCommandTime = 0;
// const unsigned long WATCHDOG_TIMEOUT_MS = 1000;

void processTCPdata(uint8_t* buffer) {
    uint8_t calculated_checksum= 0;
    for (int i = 1; i < sizeof(GimbalCommandTCP) - 1; i++) {
        calculated_checksum += buffer[i];
    }

    if (calculated_checksum != buffer[sizeof(GimbalCommandTCP) - 1]) {
        Serial.println("TCP Warning: Checksum failed. Dropping packet.");
        return; // Abort processing to save the hardware!
    }

    memcpy(&incomingTCPCmd, buffer, sizeof(GimbalCommandTCP)); 

    switch (incomingTCPCmd.cmd_id) {
        case 1:
            sendAutoCalibrationCommand();
            break;
        case 2:
            sendRecenterCommand();
            break;
        case 3:
            sendTestPacket();
            break;
        case 4:
            sendMoveSpeedCommand(incomingTCPCmd.pitch, incomingTCPCmd.roll, incomingTCPCmd.yaw);
            break;
        case 5:
            sendMoveJointCommand(incomingTCPCmd.pitch, incomingTCPCmd.roll, incomingTCPCmd.yaw, incomingTCPCmd.time);
            break;
        default:
            Serial.println("Error: Unknown Command ID");
            break;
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
            activeClient.setNoDelay(true);
            Serial.println("MATLAB connected via TCP");
        } else {
            WiFiClient rejectClient = tcpServer.available();
            rejectClient.stop();
            Serial.println("Rejected secondary TCP connectiont");
        }
    }

    if(activeClient && activeClient.connected()) {

        if(activeClient && activeClient.connected()) {
            int packetsProcessed = 0;
            const int MAX_PACKETS_PER_LOOP = 3;

            while (activeClient.available() >= sizeof(GimbalCommandTCP) && packetsProcessed < MAX_PACKETS_PER_LOOP){
                if (activeClient.peek() == 0xFF) {
                    uint8_t buffer[sizeof(GimbalCommandTCP)];
                    activeClient.read(buffer, sizeof(GimbalCommandTCP));
                    processTCPdata(buffer);
                    packetsProcessed++;
                } else {
                    activeClient.read();
                    // Serial.println("TCP Warning: Packet out of sync. Realigning...");
                }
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