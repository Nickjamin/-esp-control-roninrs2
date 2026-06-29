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

// unsigned long lastCommandTime = 0;
// const unsigned long WATCHDOG_TIMEOUT_MS = 1000;

void processData(uint8_t* buffer) {
    uint8_t calculated_checksum= 0;
    for (int i = 1; i < sizeof(GimbalCommand) - 1; i++) {
        calculated_checksum += buffer[i];
    }

    if (calculated_checksum != buffer[sizeof(GimbalCommand) - 1]) {
        Serial.println("TCP Warning: Checksum failed. Dropping packet.");
        return; // Abort processing to save the hardware!
    }

    memcpy(&incomingCmd, buffer, sizeof(GimbalCommand)); 

    switch (incomingCmd.cmd_id) {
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
            sendMoveSpeedCommand(incomingCmd.pitch, incomingCmd.roll, incomingCmd.yaw);
            break;
        case 5:
            sendMoveJointCommand(incomingCmd.pitch, incomingCmd.roll, incomingCmd.yaw, incomingCmd.time);
            break;
        default:
            Serial.println("Error: Unknown Command ID");
            break;
    }
}

// void parseTCPCommand( const char* cmd) {
//     if (strcmp(cmd, "RECENTER") == 0){
//         sendRecenterCommand();
//     } else if (strcmp(cmd, "CALIBRATE") == 0) {
//         sendAutoCalibrationCommand();
//     } else if (strcmp(cmd, "TEST") == 0) {
//         sendTestPacket();
//     } else if (strncmp(cmd,"MOVE:",5) == 0) {
//         float p,r,y,t;
//         if (sscanf(cmd, "MOVE:%f,%f,%f,%f", &p, &r, &y, &t) == 4) {
//             sendMoveJointCommand(p,r,y,t);
//         } else {
//             Serial.println("TCP Parse Error: Invlaid MOVE command format");
//         }
//         } else if (strncmp(cmd,"SPEED:",6) == 0){
//         float p,r,y;
//         if (sscanf(cmd, "SPEED:%f,%f,%f", &p, &r, &y) == 3) {
//             sendMoveSpeedCommand(p,r,y);
//         } else {
//             Serial.println("TCP Parse Error: Invlaid SPEED command format");
//         }
//     } else {
//         Serial.print("TCP Warning: command received -> ");
//         Serial.println(cmd);
//     }
     
// }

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

        while (activeClient.available() >= sizeof(GimbalCommand) && packetsProcessed < MAX_PACKETS_PER_LOOP){
            if (activeClient.peek() == 0xFF) {
                uint8_t buffer[sizeof(GimbalCommand)];
                activeClient.read(buffer, sizeof(GimbalCommand));
                processData(buffer);
                packetsProcessed++;
            } else {
                activeClient.read();
                // Serial.println("TCP Warning: Packet out of sync. Realigning...");
            }
        }
    }

        // static char buffer[1024];
        // static int bufIndex = 0;

        // if (activeClient.available()){
        //     char c = activeClient.read();

        //     if(c == '\n' || c == '\r') {
        //         if (bufIndex > 0) {
        //             buffer[bufIndex] = '\0';
        //             parseTCPCommand(buffer);
        //             bufIndex = 0;
        //         }
        //     } else if (bufIndex < sizeof(buffer) -1) {
        //         buffer[bufIndex++] = c;
        //     }
        // }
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