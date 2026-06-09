#include "gimbal.h"
#include "crc.h"
#include "ws.h"
#include <ESP32-TWAI-CAN.hpp>

uint8_t rxBuffer[128]; 
int rxIndex = 0;
int expectedLength = 0;

uint8_t testPacket[26] = {0xAA, 0x1A, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 
        0x22, 0x11, 0xA2, 0x42, 0x0E, 0x00, 0x20, 0x00, 
        0x30, 0x00, 0x40, 0x00, 0x01, 0x14, 0x7B, 0x40, 
        0x97, 0xBE};

void initGimbal(){
    ESP32Can.setPins(CAN_TX, CAN_RX);

    if(ESP32Can.begin(ESP32Can.convertSpeed(1000))) {
        Serial.println("CAN bus started");
    } else {
        Serial.println("CAN bus failed");
    }
}

void sendDjiFrame(uint8_t* buffer, uint16_t length){
    if (length < 16) {
        Serial.println("Error: Frame too short to be valid.");
        return;
    }
    
    // 1. Calculate and inject Header Checksum (First 10 bytes)
    uint16_t crc16 = dji_crc16_init();
    crc16 = dji_crc16_update(crc16, buffer, 10);
    crc16 = dji_crc16_finalize(crc16);
    
    buffer[10] = crc16 & 0xFF;        // LSB first
    buffer[11] = (crc16 >> 8) & 0xFF; // MSB
    
    // 2. Calculate and inject Whole Frame Checksum
    uint32_t crc32 = dji_crc32_init();
    crc32 = dji_crc32_update(crc32, buffer, length - 4); // everything except the slot for CRC32
    crc32 = dji_crc32_finalize(crc32);
    
    buffer[length - 4] = crc32 & 0xFF;
    buffer[length - 3] = (crc32 >> 8) & 0xFF;
    buffer[length - 2] = (crc32 >> 16) & 0xFF;
    buffer[length - 1] = (crc32 >> 24) & 0xFF;

    // 3. Trasmit over CAN Bus
    uint32_t djiCanId = 0x223;
    int bytesSent = 0;

    while (bytesSent < length){
        CanFrame tmpFrame = {0};
        tmpFrame.identifier = djiCanId;
        tmpFrame.extd = 0;

        int bytesToSend = length - bytesSent;
        if (bytesToSend > 8) bytesToSend = 8;

        tmpFrame.data_length_code = bytesToSend;

        for (int i = 0; i <bytesToSend; i++){
            tmpFrame.data[i] = buffer[bytesSent + i];
        }

        ESP32Can.writeFrame(tmpFrame);
        bytesSent += bytesToSend;
        delay(1);
    }
}


void readDjiResponse(){
    CanFrame rxFrame;

    if (ESP32Can.readFrame(rxFrame,0)){
        if(rxFrame.identifier == 0x222){

            for (int i = 0; i < rxFrame.data_length_code; i++){
                rxBuffer[rxIndex++] = rxFrame.data[i];
            }

            if (rxIndex == rxFrame.data_length_code && rxBuffer[0] == 0xAA) {
                expectedLength = rxBuffer[1] | ((rxBuffer[2] & 0x03) << 8);
            }

            if (rxBuffer[14] != 0x00){
                Serial.printf("Gimbal returned error code: 0x%02X\n", rxBuffer[14]);
            } else {
                Serial.println("Gimbal received and executed command successfuly");
                
                if (rxIndex >= expectedLength && expectedLength > 0){
                    if(rxBuffer[12] == 0x0E && rxBuffer[13] == 0x02){
                        int16_t yaw_raw   = (rxBuffer[17] << 8) | rxBuffer[16];
                        int16_t roll_raw  = (rxBuffer[19] << 8) | rxBuffer[18];
                        int16_t pitch_raw = (rxBuffer[21] << 8) | rxBuffer[20];

                        float yaw   = yaw_raw / 10.0f;
                        float roll  = roll_raw / 10.0f;
                        float pitch = pitch_raw / 10.0f;

                        sendGimbalPosition(pitch, roll, yaw);

                        Serial.printf("Angles -> Yaw: %.1f, Roll: %.1f, Pitch: %.1f\n", yaw, roll, pitch);
                    }
                }
            }

            rxIndex = 0;
            expectedLength = 0;
        }
    }
}

void requestGimbalJointAngles(){
    uint8_t packet[19] = {
        // header
        0xAA,               // Start of Frame (SoF)
        0x13, 0x00,         // Length
        0x00,               // CmdType
        0x00,               // Encryption (always 0)
        0x00, 0x00, 0x00,   // Reserved  (always 0)
        0x00, 0x00,         // Serial Number (always 0)
        0x00, 0x00,         // CRC16 Placeholder (will be overwritten)
        // data
        0x0E,               // CmdSet (always 0x0E for gimbal rs 2)
        0x02,               // CmdID (command code)
        0x02,               // CmdData (rest of data)
        // CRC32 Placeholder
        0x00, 0x00, 0x00, 0x00
    };

    sendDjiFrame(packet, sizeof(packet));
    Serial.println("Sent to Gimbal: Joint Angle Request");
}

void sendRecenterCommand(){
    uint8_t packet[19] = {
        // header
        0xAA,               // Start of Frame (SoF)
        0x13, 0x00,         // Length
        0x00,               // CmdType
        0x00,               // Encryption (always 0)
        0x00, 0x00, 0x00,   // Reserved  (always 0)
        0x00, 0x00,         // Serial Number (always 0)
        0x00, 0x00,         // CRC16 Placeholder (will be overwritten)
        // data
        0x0E,               // CmdSet (always 0x0E for gimbal rs 2)
        0x0E,               // CmdID (command code)
        0x01,               // CmdData (rest of data)
        // CRC32 Placeholder
        0x00, 0x00, 0x00, 0x00
    };

    sendDjiFrame(packet, sizeof(packet));
    Serial.println("Sent to Gimbal: Recenter Command");
}

void sendAutoCalibrationCommand(){
    uint8_t packet[21] = {
        // header
        0xAA,               // Start of Frame (SoF)
        0x15, 0x00,         // Length
        0x00,               // CmdType
        0x00,               // Encryption (always 0)
        0x00, 0x00, 0x00,   // Reserved  (always 0)
        0x00, 0x00,         // Serial Number (always 0)
        0x00, 0x00,         // CRC16 Placeholder (will be overwritten)
        // data
        0x0E,               // CmdSet (always 0x0E for gimbal rs 2)
        0x0F,               // CmdID (command code)
        0x00,               // CmdData (rest of data)
        0x01,               
        0x01,
        // CRC32 Placeholder
        0x00, 0x00, 0x00, 0x00
    };

    sendDjiFrame(packet, sizeof(packet));
    Serial.println("Sent to Gimbal: Auto Calibration Command");
}






void sendTestPacket(){
    int totalBytes = sizeof(testPacket);
    int bytesSent = 0;

    uint32_t djiCanId = 0x223;

    Serial.println("Sending test packet...");

    while (bytesSent < totalBytes){
        CanFrame tmpFrame = {0};
        tmpFrame.identifier = djiCanId;
        tmpFrame.extd = 0;

        int bytesToSend = totalBytes - bytesSent;
        if (bytesToSend > 8) bytesToSend = 8;

        tmpFrame.data_length_code = bytesToSend;

        for (int i = 0; i < bytesToSend; i++){
            tmpFrame.data[i] = testPacket[bytesSent + i];
        }

        ESP32Can.writeFrame(tmpFrame);

        bytesSent += bytesToSend;

        delay(1);
    }

    Serial.println("...full test packet sent");
}
