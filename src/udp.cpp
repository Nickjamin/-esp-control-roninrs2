#include "udp.h"
#include "gimbal.h"
#include <WiFi.h>
#include <WiFiUdp.h>

WiFiUDP udp;
const int UDP_PORT = 5050;

#pragma pack(push, 1) 
struct GimbalCommandUDP {
    uint8_t start_byte;
    uint8_t cmd_id;
    int16_t pitch;
    int16_t roll;
    int16_t yaw;
    uint8_t time;
    uint8_t checksum;
};
#pragma pack(pop)

GimbalCommandUDP incomingUDPCmd;

void processUDPdata(uint8_t* buffer) {
    uint8_t calculated_checksum = 0;
    for (int i = 1; i < sizeof(GimbalCommandUDP) - 1; i++) {
        calculated_checksum += buffer[i];
    }

    if (calculated_checksum != buffer[sizeof(GimbalCommandUDP) - 1]) {
        // Serial.println("UDP Warning: Checksum failed."); // Commented out for speed
        return; 
    }

    memcpy(&incomingUDPCmd, buffer, sizeof(GimbalCommandUDP)); 

    switch (incomingUDPCmd.cmd_id) {
        case 1: sendAutoCalibrationCommand(); break;
        case 2: sendRecenterCommand(); break;
        case 3: sendTestPacket(); break;
        case 4: sendMoveSpeedCommand(incomingUDPCmd.pitch, incomingUDPCmd.roll, incomingUDPCmd.yaw); break;
        case 5: sendMoveJointCommand(incomingUDPCmd.pitch, incomingUDPCmd.roll, incomingUDPCmd.yaw, incomingUDPCmd.time); break;
        default: break;
    }
}

void initUDP(){
    udp.begin(UDP_PORT);
    Serial.printf("UDP Server listening on port %d\n", UDP_PORT);
}

void handleUDP(){
    int packetSize = udp.parsePacket();
    
    // If we received data
    if (packetSize > 0) {
        // If MATLAB blasts us with multiple packets, we only care about the latest one.
        // Reading drains the buffer.
        while (packetSize >= sizeof(GimbalCommandUDP)) {
            uint8_t buffer[sizeof(GimbalCommandUDP)];
            udp.read(buffer, sizeof(GimbalCommandUDP));
            
            if (buffer[0] == 0xFF) {
                processUDPdata(buffer);
            }
            
            // Check if there are more packets waiting in the buffer
            packetSize = udp.parsePacket();
        }
        
        // Flush any remaining garbage bytes to keep the pipe clean
        udp.flush();
    }
}