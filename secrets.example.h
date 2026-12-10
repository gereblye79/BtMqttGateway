#pragma once

const char* ssid = "WIFI_SSID";
const char* password = "WIFI_PASSWORD";

// Servers and ports are paired by their positions in the arrays.
const char* const mqttServers[] = {"mqtt.example.com", "backup.example.com"};
const uint16_t mqttPorts[] = {1883, 1883};
#define MQTTUSER "MQTT_USERNAME"
#define MQTTPASSWORD "MQTT_PASSWORD"
#define OTA_PASSWORD "OTA_PASSWORD"
