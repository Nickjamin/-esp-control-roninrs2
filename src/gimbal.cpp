#include "gimbal.h"
#include "crc.h"
#include "ws.h"
#include <ESP32-TWAI-CAN.hpp>

GimbalTelemetry currentTelemetry;
SemaphoreHandle_t telemetryMutex = NULL;

uint8_t rxBuffer[128];
int rxIndex = 0;
int expectedLength = 0;
uint16_t packetSeqNum = 0;

uint8_t testPacket[26] = {
    0xAA,
    0x1A, 0x00,
    0x03,
    0x00,
    0x00, 0x00, 0x00,
    0x22, 0x11,
    0xA2, 0x42,
    //data
    0x0E,
    0x00,
    0x20, 0x00,0x30, 0x00, 0x40, 0x00, 0x01, 0x14,

    0x7B, 0x40, 0x97, 0xBE};

void initGimbal() {
    ESP32Can.setPins(CAN_TX, CAN_RX);
    if (ESP32Can.begin(ESP32Can.convertSpeed(1000))) {
        Serial.println("CAN bus started");
    } else {
        Serial.println("CAN bus failed");
    }
}

void sendDjiFrame(uint8_t *buffer, uint16_t length) {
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

    while (bytesSent < length) {
        CanFrame tmpFrame = {0};
        tmpFrame.identifier = djiCanId;
        tmpFrame.extd = 0;

        int bytesToSend = length - bytesSent;
        if (bytesToSend > 8)
            bytesToSend = 8;

        tmpFrame.data_length_code = bytesToSend;

        for (int i = 0; i < bytesToSend; i++) {
            tmpFrame.data[i] = buffer[bytesSent + i];
        }

        ESP32Can.writeFrame(tmpFrame);
        bytesSent += bytesToSend;
    }
}

unsigned long lastThroughputPrint = 0;
volatile int canMessagesReceived = 0;

void checkThroughput() {
    canMessagesReceived++;
    unsigned long currentMillis = millis();
    if (currentMillis - lastThroughputPrint >= 1000) {
        Serial.printf("CAN Throughput: %d msgs/sec\n", canMessagesReceived);
        
        // Reset for the next second
        canMessagesReceived = 0;
        lastThroughputPrint = currentMillis;
    }
}

void readDjiResponse() {
    CanFrame rxFrame;
    
    // Timeout safeguard: clear a hung buffer if the bus drops a packet halfway
    static uint32_t lastRxTime = 0;
    if (rxIndex > 0 && (millis() - lastRxTime > 20)) {
        rxIndex = 0;
        expectedLength = 0;
    }

    // Lambda to slide the buffer to the next potential SOF instead of throwing it all away
    auto shiftBufferToNextSOF = []() {
        int nextSOF = -1;
        for (int j = 1; j < rxIndex; j++) {
            if (rxBuffer[j] == 0xAA) {
                nextSOF = j;
                break;
            }
        }
        if (nextSOF != -1) {
            int newLen = rxIndex - nextSOF;
            memmove(rxBuffer, rxBuffer + nextSOF, newLen);
            rxIndex = newLen;
        } else {
            rxIndex = 0;
        }
        expectedLength = 0;
    };

    while (ESP32Can.readFrame(rxFrame, portMAX_DELAY)) {
        lastRxTime = millis();

        if (rxFrame.identifier == 0x222) { // DJI CAN Tx ID
            
            for (int i = 0; i < rxFrame.data_length_code; i++) {
                uint8_t incomingByte = rxFrame.data[i];

                if (rxIndex == 0 && incomingByte != 0xAA) continue;

                if (rxIndex < sizeof(rxBuffer)) {
                    rxBuffer[rxIndex++] = incomingByte;
                } else {
                    // Hard overflow. The sliding window failed to catch garbage. Reset.
                    Serial.println("hard overflow, reseting reading");
                    rxIndex = 0; 
                    continue;
                }

                // Buffer Evaluation Loop (Sliding Window)
                bool reevaluate = true;
                while (reevaluate && rxIndex > 0) {
                    reevaluate = false;

                    // 1. Need at least 3 bytes to determine the length
                    if (rxIndex < 3) break;

                    expectedLength = rxBuffer[1] | ((rxBuffer[2] & 0x03) << 8);

                    // Sanity check: DJI headers are a minimum of 12 bytes
                    if (expectedLength < 12 || expectedLength > sizeof(rxBuffer)) {
                        shiftBufferToNextSOF();
                        reevaluate = true; 
                        continue;
                    }

                    // 2. Need 12 bytes to check the Header CRC16
                    if (rxIndex < 12) break;

                    uint16_t calcCrc = dji_crc16_init();
                    calcCrc = dji_crc16_update(calcCrc, rxBuffer, 10);
                    calcCrc = dji_crc16_finalize(calcCrc);
                    uint16_t packetCrc = rxBuffer[10] | (rxBuffer[11] << 8);

                    if (calcCrc != packetCrc) {
                        // False SOF sync. Header is corrupt. Slide window.
                        Serial.println("False SOF sync, sliding window");
                        shiftBufferToNextSOF();
                        reevaluate = true;
                        continue;
                    }

                    // 3. Need the whole packet to verify Payload CRC32
                    if (rxIndex < expectedLength) break;

                    uint32_t calcCrc32 = dji_crc32_init();
                    calcCrc32 = dji_crc32_update(calcCrc32, rxBuffer, expectedLength - 4); 
                    calcCrc32 = dji_crc32_finalize(calcCrc32);

                    uint32_t packetCrc32 = rxBuffer[expectedLength - 4] | 
                                          (rxBuffer[expectedLength - 3] << 8) | 
                                          (rxBuffer[expectedLength - 2] << 16) | 
                                          (rxBuffer[expectedLength - 1] << 24);

                    if (calcCrc32 == packetCrc32) {
                        // checkThroughput();
                        // Check Bit 5 of CmdType (rxBuffer[3]) to determine frame type
                        bool isReplyFrame = (rxBuffer[3] & (1 << 5)) != 0;

                        if (isReplyFrame) {
                            // It's a REPLY frame. rxBuffer[14] is the return code.
                            if (rxBuffer[14] != 0x00) {
                                Serial.printf("Gimbal returned error code: 0x%02X for CmdID 0x%02X\n", rxBuffer[14], rxBuffer[13]);
                            } else if (rxBuffer[12] == 0x0E && rxBuffer[13] == 0x02) {
                                // Handle successful reply for "Obtain Handheld Gimbal Information"
                                int16_t yaw_raw   = (rxBuffer[17] << 8) | rxBuffer[16];
                                int16_t roll_raw  = (rxBuffer[19] << 8) | rxBuffer[18];
                                int16_t pitch_raw = (rxBuffer[21] << 8) | rxBuffer[20];

                                if (xSemaphoreTake(telemetryMutex, (TickType_t) 1) == pdTRUE) {
                                    if (rxBuffer[15] == 0x02) {
                                        currentTelemetry.pitch = pitch_raw ;
                                        currentTelemetry.roll = roll_raw ;
                                        currentTelemetry.yaw = yaw_raw;
                                        currentTelemetry.joints_updated = true;
                                    } else if (rxBuffer[15] == 0x01) {
                                        currentTelemetry.att_pitch = pitch_raw;
                                        currentTelemetry.att_roll  = roll_raw;
                                        currentTelemetry.att_yaw   = yaw_raw;
                                        currentTelemetry.att_updated = true;
                                    }
                                    xSemaphoreGive(telemetryMutex);
                                }
                            }
                        } else {
                            // It's a COMMAND frame (like a Parameter Push from the gimbal)
                            // rxBuffer[14] is the first byte of the data payload!
                            
                            if (rxBuffer[12] == 0x0E && rxBuffer[13] == 0x08) {
                                // Handheld Gimbal Parameter Push
                                uint8_t ctrl_byte = rxBuffer[14]; // This is your 0x07!
                                
                                // Bit 0: Angle information valid symbol
                                if ((ctrl_byte & 0x01) == 0x01) {
                                    
                                    int16_t att_yaw_raw   = (rxBuffer[16] << 8) | rxBuffer[15];
                                    int16_t att_roll_raw  = (rxBuffer[18] << 8) | rxBuffer[17];
                                    int16_t att_pitch_raw = (rxBuffer[20] << 8) | rxBuffer[19];

                                    int16_t joint_yaw_raw   = (rxBuffer[22] << 8) | rxBuffer[21];
                                    int16_t joint_roll_raw  = (rxBuffer[24] << 8) | rxBuffer[23];
                                    int16_t joint_pitch_raw = (rxBuffer[26] << 8) | rxBuffer[25];

                                    if (xSemaphoreTake(telemetryMutex, (TickType_t) 1) == pdTRUE) {
                                        currentTelemetry.att_yaw   = att_yaw_raw;
                                        currentTelemetry.att_roll  = att_roll_raw;
                                        currentTelemetry.att_pitch = att_pitch_raw;
                                        currentTelemetry.att_updated = true;

                                        currentTelemetry.yaw   = joint_yaw_raw;
                                        currentTelemetry.roll  = joint_roll_raw;
                                        currentTelemetry.pitch = joint_pitch_raw;
                                        currentTelemetry.joints_updated = true;

                                        xSemaphoreGive(telemetryMutex);
                                    }
                                }
                            }
                        }
                    } else {
                        // A legitimate frame that got corrupted. Drop it.
                        Serial.print(">>Corrupted frame: ");
                        for(int i = 0; i < rxIndex; i++){
                            Serial.printf("%02X ", rxBuffer[i]);
                        }
                        Serial.println();
                    }
                    
                    // Clean up state machine for the next packet
                    rxIndex = 0;
                    expectedLength = 0;
                }
            }
        }
    }
}


void startParameterPush(){
    packetSeqNum++;
    uint8_t packet[19] = {
        // header
        0xAA,             // Start of Frame (SoF)
        0x13, 0x00,       // Length
        0x03,             // CmdType
        0x00,             // Encryption (always 0)
        0x00, 0x00, 0x00, // Reserved  (always 0)
        (uint8_t)(packetSeqNum & 0xFF), (uint8_t)((packetSeqNum >> 8) & 0xFF),       // Sequence counter
        0x00, 0x00,       // CRC16 Placeholder (will be overwritten)
        // data
        0x0E, // CmdSet (always 0x0E for gimbal rs 2)
        0x07, // CmdID (command code)
        0x01, // CmdData (rest of data)
        // CRC32 Placeholder
        0x00, 0x00, 0x00, 0x00};

    sendDjiFrame(packet, sizeof(packet));
    Serial.printf("Sent to Gimbal: Parameter Push Start (%d)\n", packetSeqNum);
}


void stopParameterPush(){
    packetSeqNum++;
    uint8_t packet[19] = {
        // header
        0xAA,             // Start of Frame (SoF)
        0x13, 0x00,       // Length
        0x03,             // CmdType
        0x00,             // Encryption (always 0)
        0x00, 0x00, 0x00, // Reserved  (always 0)
        (uint8_t)(packetSeqNum & 0xFF), (uint8_t)((packetSeqNum >> 8) & 0xFF),       // Sequence counter
        0x00, 0x00,       // CRC16 Placeholder (will be overwritten)
        // data
        0x0E, // CmdSet (always 0x0E for gimbal rs 2)
        0x07, // CmdID (command code)
        0x02, // CmdData (rest of data)
        // CRC32 Placeholder
        0x00, 0x00, 0x00, 0x00};

    sendDjiFrame(packet, sizeof(packet));
    Serial.printf("Sent to Gimbal: Parameter Push Stop (%d)\n", packetSeqNum);
}

void requestGimbalJointAngles() {
    packetSeqNum++;
    uint8_t packet[19] = {
        // header
        0xAA,             // Start of Frame (SoF)
        0x13, 0x00,       // Length
        0x03,             // CmdType
        0x00,             // Encryption (always 0)
        0x00, 0x00, 0x00, // Reserved  (always 0)
        (uint8_t)(packetSeqNum & 0xFF), (uint8_t)((packetSeqNum >> 8) & 0xFF),       // Sequence counter
        0x00, 0x00,       // CRC16 Placeholder (will be overwritten)
        // data
        0x0E, // CmdSet (always 0x0E for gimbal rs 2)
        0x02, // CmdID (command code)
        0x02, // CmdData (rest of data)
        // CRC32 Placeholder
        0x00, 0x00, 0x00, 0x00};

    sendDjiFrame(packet, sizeof(packet));
    // Serial.printf("Sent to Gimbal: Joint Angle Request (%d)\n", packetSeqNum);
}

void requestGimbalAttitudeAngle(){
    packetSeqNum++;
    uint8_t packet[19] = {
        // header
        0xAA,             // Start of Frame (SoF)
        0x13, 0x00,       // Length
        0x03,             // CmdType
        0x00,             // Encryption (always 0)
        0x00, 0x00, 0x00, // Reserved  (always 0)
        (uint8_t)(packetSeqNum & 0xFF), (uint8_t)((packetSeqNum >> 8) & 0xFF),       // Sequence counter
        0x00, 0x00,       // CRC16 Placeholder (will be overwritten)
        // data
        0x0E, // CmdSet (always 0x0E for gimbal rs 2)
        0x02, // CmdID (command code)
        0x01, // CmdData (rest of data)
        // CRC32 Placeholder
        0x00, 0x00, 0x00, 0x00};

    sendDjiFrame(packet, sizeof(packet));
    // Serial.printf("Sent to Gimbal: Attitude Angle Request (%d)\n", packetSeqNum);
}

void sendRecenterCommand(){
    packetSeqNum++;
    uint8_t packet[20] = {
        // header
        0xAA,             // Start of Frame (SoF)
        0x14, 0x00,       // Length
        0x03,             // CmdType
        0x00,             // Encryption (always 0)
        0x00, 0x00, 0x00, // Reserved  (always 0)
        (uint8_t)(packetSeqNum & 0xFF), (uint8_t)((packetSeqNum >> 8) & 0xFF),
        0x00, 0x00,       // CRC16 Placeholder (will be overwritten)
        // data
        0x0E, // CmdSet (always 0x0E for gimbal rs 2)
        0x0E, // CmdID (command code)
        0xFE, // keep same operating mode
        0x01, // CmdData (rest of data)
        // CRC32 Placeholder
        0x00, 0x00, 0x00, 0x00
    };

    sendDjiFrame(packet, sizeof(packet));
    Serial.printf("Sent to Gimbal: Recenter Command (%d)\n", packetSeqNum);
}

void sendAutoCalibrationCommand(){
    packetSeqNum++;
    uint8_t packet[21] = {
        // header
        0xAA,             // Start of Frame (SoF)
        0x15, 0x00,       // Length
        0x03,             // CmdType
        0x00,             // Encryption (always 0)
        0x00, 0x00, 0x00, // Reserved  (always 0)
        (uint8_t)(packetSeqNum & 0xFF), (uint8_t)((packetSeqNum >> 8) & 0xFF),
        0x00, 0x00,       // CRC16 Placeholder (will be overwritten)
        // data
        0x0E, // CmdSet (always 0x0E for gimbal rs 2)
        0x0F, // CmdID (command code)
        0x00, // CmdData (rest of data)
        0x01,
        0x01,
        // CRC32 Placeholder
        0x00, 0x00, 0x00, 0x00};

    sendDjiFrame(packet, sizeof(packet));
    Serial.printf("Sent to Gimbal: Auto Calibration Command (%d)\n", packetSeqNum);
}


void sendMoveJointCommand(int16_t pitch, int16_t roll, int16_t yaw, uint8_t time_sec){
    // int16_t yaw_int = (int16_t)(yaw * 10.0f);
    // int16_t roll_int = (int16_t)(roll * 10.0f);
    // int16_t pitch_int = (int16_t)(pitch * 10.0f);
    
    // // Time is in 0.1 second units (e.g., 2.0 seconds = 20)
    // uint8_t time_int = (uint8_t)(time_sec * 10.0f);

    packetSeqNum++;

    uint8_t packet[26] = {
        // --- Header (12 bytes) ---
        0xAA,             // SOF
        0x1A, 0x00,       // Length (26 bytes total -> 0x001A, LSB first)
        0x03,             // CmdType (Reply Required)
        0x00,             // Encryption (none)
        0x00, 0x00, 0x00, // Reserved
        (uint8_t)(packetSeqNum & 0xFF), (uint8_t)((packetSeqNum >> 8) & 0xFF),
        0x00, 0x00,       // CRC16 Placeholder

        // --- Data Segment (10 bytes) ---
        0x0E,             // CmdSet 
        0x00,             // CmdID (Position Control)
        
        static_cast<uint8_t>(yaw & 0xFF), static_cast<uint8_t>((yaw >> 8) & 0xFF),
        static_cast<uint8_t>(roll & 0xFF), static_cast<uint8_t>((roll >> 8) & 0xFF),
        static_cast<uint8_t>(pitch & 0xFF), static_cast<uint8_t>((pitch >> 8) & 0xFF),
        
        // Control Byte: 
        // Bits [3:1] = 0 (Axes Valid), Bit [0] = 1 (Absolute Control Mode)
        0x01,             
        
        // Time for action
        time_sec,

        // --- CRC32 Placeholder (4 bytes) ---
        0x00, 0x00, 0x00, 0x00
    };

    sendDjiFrame(packet, sizeof(packet));
    // Serial.printf("Sent Position Cmd -> P:%.1f R:%.1f Y:%.1f T:%ds (%d)\n", pitch / 10.0f, roll / 10.0f, yaw / 10.0f, time_sec, packetSeqNum);
}

void sendMoveSpeedCommand(int16_t pitch_speed, int16_t roll_speed, int16_t yaw_speed){
    // int16_t yaw_int = (int16_t)(yaw_speed * 10.0f);
    // int16_t roll_int = (int16_t)(roll_speed * 10.0f);
    // int16_t pitch_int = (int16_t)(pitch_speed * 10.0f);

    packetSeqNum++;

    uint8_t packet[26] = {
        // --- Header (12 bytes) ---
        0xAA,             // SOF
        0x1A, 0x00,       // Length (26 bytes total -> 0x001A, LSB first)
        0x03,             // CmdType (Reply Required)
        0x00,             // Encryption (none)
        0x00, 0x00, 0x00, // Reserved
        (uint8_t)(packetSeqNum & 0xFF), (uint8_t)((packetSeqNum >> 8) & 0xFF),
        0x00, 0x00,       // CRC16 Placeholder

        // --- Data Segment (10 bytes) ---
        0x0E,             // CmdSet 
        0x01,             // CmdID (Position Control)
        
        // yaw, roll, pitch split
        static_cast<uint8_t>(yaw_speed & 0xFF), static_cast<uint8_t>((yaw_speed >> 8) & 0xFF),
        static_cast<uint8_t>(roll_speed & 0xFF), static_cast<uint8_t>((roll_speed >> 8) & 0xFF),
        static_cast<uint8_t>(pitch_speed & 0xFF), static_cast<uint8_t>((pitch_speed >> 8) & 0xFF),
        
        // Control Byte: 
        // Bits [3:1] = 0 (Axes Valid), Bit [0] = 1 (Absolute Control Mode)
        0x88,             

        // --- CRC32 Placeholder (4 bytes) ---
        0x00, 0x00, 0x00, 0x00
    };

    sendDjiFrame(packet, sizeof(packet));
    // Serial.printf("Sent Speed Cmd -> P:%.1f R:%.1f Y:%.1f (%d)\n", pitch_speed / 10.0f, roll_speed / 10.0f, yaw_speed / 10.0f, packetSeqNum);
}

void sendTestPacket() {
    int totalBytes = sizeof(testPacket);
    int bytesSent = 0;

    uint32_t djiCanId = 0x223;

    Serial.println("Sending test packet...");

    while (bytesSent < totalBytes) {
        CanFrame tmpFrame = {0};
        tmpFrame.identifier = djiCanId;
        tmpFrame.extd = 0;

        int bytesToSend = totalBytes - bytesSent;
        if (bytesToSend > 8)
            bytesToSend = 8;

        tmpFrame.data_length_code = bytesToSend;

        for (int i = 0; i < bytesToSend; i++) {
            tmpFrame.data[i] = testPacket[bytesSent + i];
        }

        ESP32Can.writeFrame(tmpFrame);

        bytesSent += bytesToSend;
    }

    Serial.println("...full test packet sent");
}