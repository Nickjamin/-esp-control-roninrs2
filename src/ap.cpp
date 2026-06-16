#include "ap.h"

#include <WiFi.h>

const char *ssid = "Ronin_Gimbal_AP";
const char *password = "12345678";

void initAP(){
    WiFi.mode(WIFI_AP);

    WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
        Serial.print("Device connected with MAC address: ");
        for(int i = 0; i < 6; i++){
            Serial.printf("%02X", info.wifi_ap_staconnected.mac[i]);
            if(i < 5) Serial.print(":");
        }   
        Serial.println();
    }, ARDUINO_EVENT_WIFI_AP_STACONNECTED);

    WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info)
                 {
        Serial.print("Device disconnected with MAC address: ");
        for(int i = 0; i < 6; i++){
            Serial.printf("%02X", info.wifi_ap_stadisconnected.mac[i]);
            if(i < 5) Serial.print(":");
        }   
        Serial.println(); 
    }, ARDUINO_EVENT_WIFI_AP_STADISCONNECTED);

    if (!WiFi.softAP(ssid, password)){
        Serial.println("Failed to start AP");
        return;
    }

    Serial.printf("WiFi AP started, SSID: %s, IP: ", ssid);
    Serial.println(WiFi.softAPIP());
}