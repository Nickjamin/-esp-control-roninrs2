#include "usb.h"
#include "gimbal.h"
#include "imu.h"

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

#pragma pack(push, 1)
struct GimbalTelemetryResponse {
    uint8_t start_byte;
    // uint16_t seq_num;         // Mirror the sequence number MATLAB sent
    // int16_t joint_pitch;
    // int16_t joint_roll;
    // int16_t joint_yaw;
    int16_t ax;
    int16_t ay;
    int16_t az;
    int16_t gx;
    int16_t gy;
    int16_t gz;
    int16_t att_pitch;
    int16_t att_roll;
    int16_t att_yaw;
    uint8_t checksum;
};
#pragma pack(pop)

void processData(uint8_t* buffer) {
    uint8_t calculated_checksum = 0;
    for (int i = 1; i < sizeof(GimbalCommand) - 1; i++) {
        calculated_checksum += buffer[i];
    }

    if (calculated_checksum != buffer[sizeof(GimbalCommand) - 1]) {
        Serial.println("Serial Warning: Checksum failed.");
        uint8_t nack[sizeof(GimbalCommand)] = {0};
        USBSerial.write(nack, sizeof(GimbalCommand));
        return; 
    }

    GimbalTelemetryResponse reply;
    reply.start_byte = 0xFE;
    // reply.seq_num = incomingCmd.seq_num;

    if (xSemaphoreTake(telemetryMutex, 0) == pdTRUE) { 
        // reply.joint_pitch = (int16_t)(currentTelemetry.pitch );
        // reply.joint_roll  = (int16_t)(currentTelemetry.roll);
        // reply.joint_yaw   = (int16_t)(currentTelemetry.yaw);
        reply.att_pitch   = (int16_t)(currentTelemetry.att_pitch);
        reply.att_roll    = (int16_t)(currentTelemetry.att_roll);
        reply.att_yaw     = (int16_t)(currentTelemetry.att_yaw);
        xSemaphoreGive(telemetryMutex);
    } else {
        // Mutex was locked by CAN task. Send zeros or previous cached values.
        // Do NOT block here waiting for the mutex.
        // reply.joint_pitch = 0;
        // reply.joint_roll  = 0;
        // reply.joint_yaw   = 0;
        reply.att_pitch   = 0;
        reply.att_roll    = 0;
        reply.att_yaw     = 0;
    }
    if (xSemaphoreTake(imuMutex, 0) == pdTRUE){
        reply.ax = (int16_t)(imuData.ax );
        reply.ay = (int16_t)(imuData.ay);
        reply.az = (int16_t)(imuData.az);
        reply.gx = (int16_t)(imuData.gx );
        reply.gy = (int16_t)(imuData.gy);
        reply.gz = (int16_t)(imuData.gz);
        xSemaphoreGive(imuMutex);
    } else{
        reply.ax = 0;
        reply.ay  = 0;
        reply.az   = 0;
        reply.gx = 0;
        reply.gy = 0;
        reply.gz = 0;
    }    

    uint8_t outgoing_checksum = 0;
    uint8_t* reply_bytes = (uint8_t*)&reply;
    for (int i = 1; i < sizeof(GimbalTelemetryResponse) - 1; i++) {
        outgoing_checksum += reply_bytes[i];
    }
    reply.checksum = outgoing_checksum;

    USBSerial.write((uint8_t*)&reply, sizeof(GimbalTelemetryResponse));

    // Echo bouce for latency test with matlab
    // USBSerial.write(buffer,sizeof(GimbalCommand));

    memcpy(&incomingCmd, buffer, sizeof(GimbalCommand)); 

    switch (incomingCmd.cmd_id) {
        case 1: sendAutoCalibrationCommand(); break;
        case 2: sendRecenterCommand(); break;
        case 3: sendTestPacket(); break;
        case 4: sendMoveSpeedCommand(incomingCmd.pitch, incomingCmd.roll, incomingCmd.yaw); break;
        case 5: sendMoveJointCommand(incomingCmd.pitch, incomingCmd.roll, incomingCmd.yaw, incomingCmd.time); break;
        default: break;
    }
}

void handleUSB() {
    // Static variables persist their values across function calls.
    // This allows us to exit the function and yield the CPU if a packet is only half-arrived.
    static uint8_t rxBuffer[sizeof(GimbalCommand)];
    static uint8_t rxIndex = 0;
    static bool waitingForHeader = true;

    // Drain the hardware serial FIFO buffer as fast as possible
    while (USBSerial.available() > 0) {
        uint8_t incomingByte = USBSerial.read();

        if (waitingForHeader) {
            // State 1: Hunting for the sync byte
            if (incomingByte == 0xFF) { 
                rxIndex = 0;
                rxBuffer[rxIndex++] = incomingByte;
                waitingForHeader = false; // Lock onto the stream
            }
        } else {
            // State 2: Collecting the payload
            rxBuffer[rxIndex++] = incomingByte;

            // State 3: Packet complete
            if (rxIndex >= sizeof(GimbalCommand)) {
                // Fire it off to your CRC checker and CAN bus
                processData(rxBuffer);
                
                // Reset the state machine to hunt for the next packet
                waitingForHeader = true;
                rxIndex = 0;
            }
        }
    }
}