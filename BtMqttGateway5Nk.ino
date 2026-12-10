#include <Arduino.h>
#include <NimBLEDevice.h>
#include <ArduinoOTA.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include "secrets.h"

static_assert(sizeof(mqttServers) / sizeof(mqttServers[0]) == sizeof(mqttPorts) / sizeof(mqttPorts[0]),
              "Each MQTT server must have a matching port");
const char* lwt_message = "offline";

#define HOSTNAME "ble_2_mqtt_gtw_kertszint"
#define MQTTSUFFIX "ble_2_mqtt_gtw/kertszint"
#define MQTTPREFIX "/bt2mqtt/"
#define DEBUGLED 2
#define HOSTNAME "Bt2MqttGtwKert"

WiFiClient wifiClient;
PubSubClient client(wifiClient);

bool wifiState = true;
bool DEBUG = false;
bool SERIALINIT = false;

static constexpr uint32_t scanTimeMs = 30 * 1000; // 30 seconds scan time.
void PublishDeviceData(const NimBLEAdvertisedDevice* device);

class scanCallbacks : public NimBLEScanCallbacks {
  void onDiscovered(const NimBLEAdvertisedDevice* advertisedDevice) override {}

  void onResult(const NimBLEAdvertisedDevice* advertisedDevice) override {
    if (advertisedDevice->haveName()) {
      PublishDeviceData(advertisedDevice);
    }
  }

  void onScanEnd(const NimBLEScanResults& results, int reason) override {
    NimBLEDevice::getScan()->start(scanTimeMs, false, true);
  }
} scanCallbacks;

void IRAM_ATTR resetModule() {
  RestartDevice();
}

void setup() {
  pinMode(DEBUGLED, OUTPUT);
  digitalWrite(DEBUGLED, HIGH);
  if (SERIALINIT) Serial.begin(115200);

  WiFiConnect();
  if (true == wifiState) {
    ArduinoOTA.setPort(3232);
    ArduinoOTA.setHostname(HOSTNAME);
    ArduinoOTA.setPassword(OTA_PASSWORD);

    ArduinoOTA.onStart(startOTA);
    ArduinoOTA.onEnd(endOTA);
    ArduinoOTA.onProgress(progressOTA);
    ArduinoOTA.onError(errorOTA);

    ArduinoOTA.begin();

    client.setCallback(callback);
    delay(1500);
  } else {
    RestartDevice();
  }
  MqttConnect();

  NimBLEDevice::init("BT2MQTT_GATEWAY");             // Initialize the device, you can specify a device name if you want.
  NimBLEScan* pBLEScan = NimBLEDevice::getScan();    // Create the scan object.
  pBLEScan->setScanCallbacks(&scanCallbacks, true);  // Set the callback for when devices are discovered, no duplicates.
  pBLEScan->setActiveScan(true);                     // Set active scanning, this will get more data from the advertiser.
  pBLEScan->setMaxResults(0);                        // Do not store the scan results, use callback only.
  pBLEScan->start(scanTimeMs, false, true);          // duration, not a continuation of last scan, restart to get all devices again.
  if (DEBUG) Serial.println("Scanning started...");

  digitalWrite(DEBUGLED, LOW);
}

void loop() {
  ArduinoOTA.handle();
  client.loop();
  if (WiFi.status() != WL_CONNECTED) {
    RestartDevice();
  }

  if (!client.connected()) {
    MqttConnect();
  }
}

void PublishDeviceData(const NimBLEAdvertisedDevice* device) {
  SendDataThroughMqtt(String(WiFi.RSSI()), String(MQTTPREFIX), String(MQTTSUFFIX));
  String dName = device->getName().c_str();
  String dAddress = RemoveCharFromString(device->getAddress().toString().c_str(), ':');
  dAddress.toUpperCase();
  String myTopic = MQTTPREFIX + dAddress;

  int serviceDataCount = device->getServiceDataCount();
  String hServiceData = "";

  if (serviceDataCount > 0) {
    std::string serviceData = "";
    serviceData = device->getServiceData(0);
    for (int i = 0; i < serviceData.length(); i++) {
      int a = serviceData[i];
      if (a < 16) {
        hServiceData += "0";
      }
      hServiceData += String(a, HEX);
    }
  } else {
    hServiceData = "Empty";
  }

  if (dName.startsWith("ATC_") && (hServiceData.length() == 30)) { //Xiaomi temperature and humidity
    if (DEBUG) Serial.println("[BLE] detected device name: " + dName);
    if (DEBUG) Serial.println("[BLE] detected device data: " + hServiceData);
    SendDataThroughMqtt(String((int)device->getRSSI()), myTopic, "/rssi");
    float a = (float)(ConvertHex2Dec(GetBytes(hServiceData, 6, 2, true))) / (float)100;
    SendDataThroughMqtt(String(a, 2), myTopic, "/tempc");
    float tempc = a;
    a = (float)(ConvertHex2Dec(GetBytes(hServiceData, 8, 2, true))) / (float)100;
    SendDataThroughMqtt(String(a, 2), myTopic, "/hum");
    float humi = a;
    SendDataThroughMqtt(String(ConvertHex2Dec(GetBytes(hServiceData, 12, 1, true))), myTopic, "/batt");
    a = calculateDewPoint(tempc, humi);
    SendDataThroughMqtt(String(a, 2), myTopic, "/dew");
  } else if (dName.startsWith("Qingping")) {
    if (DEBUG) Serial.println("[BLE] detected device name: " + dName);
    if (DEBUG) Serial.println("[BLE] detected device data: " + hServiceData);
    SendDataThroughMqtt(String((int)device->getRSSI()), myTopic, "/rssi");
    String device = GetBytes(hServiceData, 1, 1, false);
    if (device == "04") {
      String control = GetBytes(hServiceData, 8, 1, false);
      String payload = GetBytes(hServiceData, 10, 1, false);
      if (control == "02") {
        int batt = ConvertHex2Dec(payload);
        SendDataThroughMqtt(String(batt), myTopic, "/batt");
      } else if (control == "04") {
        SendDataThroughMqtt(String(payload), myTopic, "/contact");
      }
    }
  } else if (dName.startsWith("BWT")) {
    if (DEBUG) Serial.println("[BLE] detected device name: " + dName);
    SendDataThroughMqtt(String(dName), myTopic, "/devicename");
    SendDataThroughMqtt(String((int)device->getRSSI()), myTopic, "/rssi");
    if (DEBUG) Serial.println("[BLE] detected device data: " + hServiceData);
    SendDataThroughMqtt(String(hServiceData), myTopic, "/servicedata");
  } else if (dName != "") {
    if (DEBUG) Serial.println("[BLE] detected device name: " + dName);
    SendDataThroughMqtt(String(dName), myTopic, "/devicename");
    SendDataThroughMqtt(String((int)device->getRSSI()), myTopic, "/rssi");
    if (DEBUG) Serial.println("[BLE] detected device data: " + hServiceData);
    SendDataThroughMqtt(String(hServiceData), myTopic, "/servicedata");
  }
}

float calculateDewPoint(float temperature, float humidity) {
  const float a = 17.27;
  const float b = 237.7;
  
  float gamma = (a * temperature) / (b + temperature) + log(humidity / 100.0);
  
  float dewPoint = (b * gamma) / (a - gamma);
  
  return dewPoint;
}

int ConvertHex2Dec(String myString) {
  char cval[myString.length() + 1];
  myString.toCharArray(cval, (myString.length() + 1));
  int tmp = strtol(cval, NULL, 16);
  if (tmp > 0x7fff) {
    tmp -= 0x10000;
  }
  return tmp;
}

String GetBytes(String myString, int StartByte, int ByteLength, bool changeOrder) {
  if ((myString.length() < StartByte * 2) || (myString.length() < ((StartByte * 2) + (ByteLength * 2)))) return "";
  String tmp = myString.substring((StartByte * 2), ((StartByte * 2) + (ByteLength * 2)));

  if (true == changeOrder) {
    String s = "";
    for (int i = (ByteLength - 1); i >= 0; i--) {
      s += tmp.substring((i * 2), ((i * 2) + 2));
    }
    tmp = s;
  }
  return tmp;
}

String RemoveCharFromString(String myString, char c) {
  String tmp = "";
  char tmpc[myString.length() + 1];
  myString.toCharArray(tmpc, (myString.length() + 1));
  for (int i = 0; i < sizeof(tmpc); i++) {
    if (tmpc[i] != c) {
      tmp += tmpc[i];
    }
  }
  return tmp;
}

void WiFiConnect() {
  WiFi.mode(WIFI_STA);
  WiFi.hostname(HOSTNAME);
  WiFi.setHostname(HOSTNAME);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);
  WiFi.begin(ssid, password);
  int status = WiFi.status();//WiFi.waitForConnectResult();
  if (DEBUG) Serial.println("[WIFI] Device MAC: " + WiFi.macAddress());
  if (DEBUG) Serial.print("[WIFI] Connecting to WiFi network [");
  if (DEBUG) Serial.print(ssid);
  if (DEBUG) Serial.print("] ");
  int i = 0;
  while (status != WL_CONNECTED)
  {
    delay(100);
    status = WiFi.status();
    i++;
    if (DEBUG) Serial.print(".");
    if (i == 100) {
      if (DEBUG) Serial.println(" Connection timeout to WiFi.");
      wifiState = false;
      return;
    }
  }
  wifiState = true;
  if (DEBUG) Serial.println(" Connection to WiFi estabilished.");
  if (DEBUG) Serial.print("[WIFI] Local IP: ");
  if (DEBUG) Serial.println(WiFi.localIP());
}

void MqttConnect() {
  int retries = 1;
  String clientid = HOSTNAME;
  while (!client.connected()) {
    for (size_t i = 0; i < sizeof(mqttServers) / sizeof(mqttServers[0]); i++) {
      client.setServer(mqttServers[i], mqttPorts[i]);
      if (DEBUG) Serial.printf("[MQTT] Connecting to %s:%u ... ", mqttServers[i], mqttPorts[i]);
      if (client.connect(clientid.c_str(), MQTTUSER, MQTTPASSWORD, (String(MQTTPREFIX) + String(MQTTSUFFIX)).c_str(), 1, true, lwt_message)) {
        if (DEBUG) Serial.println("connected");
        client.subscribe((String(MQTTPREFIX) + String(MQTTSUFFIX) + String("/control")).c_str());
        break;
      }
      if (DEBUG) Serial.printf("failed, rc=%d\n", client.state());
    }
    if (!client.connected()) {
      if (DEBUG) Serial.println("[MQTT] Both servers failed; try again in 2 seconds");
      retries++;
      delay(2000);
    }
    if (retries > 10) {
      RestartDevice();
    }
  }
  SendDataThroughMqtt(String(WiFi.RSSI()), String(MQTTPREFIX), String(MQTTSUFFIX));
}

void SendDataThroughMqtt(String strPayload, String device, String topic) {
  char cTopic[device.length() + 20];
  strcpy(cTopic, device.c_str());
  strcat(cTopic, topic.c_str());
  if (DEBUG) Serial.print("[MQTT Send] Payload: ");
  if (DEBUG) Serial.print(strPayload);
  if (DEBUG) Serial.print("; Topic: ");
  if (DEBUG) Serial.println(cTopic);

  char payload[strPayload.length() + 1];
  strcpy(payload, strPayload.c_str());
  if (!client.connected()) {
    MqttConnect();
  }
  client.publish(cTopic, payload, true);
}

void callback(char* topic, byte * payload, unsigned int length) {
  if (DEBUG) Serial.print("[MQTT Rec] Topic received: ");
  String newTopic = topic;
  if (DEBUG) Serial.println(topic);

  if (DEBUG) Serial.print("[MQTT Rec] Payload received: ");
  String newPayload = String((char *)payload).substring(0, length);
  if (DEBUG) Serial.println(newPayload);

  if ((String(MQTTPREFIX) + String(MQTTSUFFIX) + "/control") == newTopic) {
    if (DEBUG) Serial.println("[MQTT Rec] Topic recogized, starting payload evaluation.");
    if (String("ON") == newPayload) {
      SendDataThroughMqtt("OFF", (String(MQTTPREFIX) + String(MQTTSUFFIX)), "/control");
      delay(2000);
      RestartDevice();
    }
  }
}

void startOTA() {
  String type;

  if (ArduinoOTA.getCommand() == U_FLASH) {
    type = "sketch";
  } else { // U_SPIFFS
    type = "filesystem";
  }

  // NOTE: if updating SPIFFS this would be the place to unmount SPIFFS using SPIFFS.end()
  Serial.println("Start updating " + type);
  digitalWrite(DEBUGLED, HIGH);
}

void endOTA() {
  Serial.println("\nEnd");
  digitalWrite(DEBUGLED, LOW);
}

void progressOTA(unsigned int progress, unsigned int total) {
  if (DEBUG) Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
  if (((progress / (total / 100)) % 2) == 0) {
    digitalWrite(DEBUGLED, LOW);
  } else {
    digitalWrite(DEBUGLED, HIGH);
  }
}

void errorOTA(ota_error_t error) {
  if (DEBUG) Serial.printf("Error[%u]: ", error);
  if (error == OTA_AUTH_ERROR && DEBUG) Serial.println("Auth Failed");
  else if (error == OTA_BEGIN_ERROR && DEBUG) Serial.println("Begin Failed");
  else if (error == OTA_CONNECT_ERROR && DEBUG) Serial.println("Connect Failed");
  else if (error == OTA_RECEIVE_ERROR && DEBUG) Serial.println("Receive Failed");
  else if (error == OTA_END_ERROR && DEBUG) Serial.println("End Failed");
  delay(5000);
  BlinkLed(10);
  digitalWrite(DEBUGLED, HIGH);
}

void BlinkLed(int cnt) {
  for (int i = 0; i < cnt; i++) {
    digitalWrite(DEBUGLED, HIGH);
    delay(1000);
    digitalWrite(DEBUGLED, LOW);
    delay(1000);
  }
}

void RestartDevice() {
  if (DEBUG) Serial.println("[DEVICE] Restarting device.");
  delay(1000);
  ESP.restart();
}