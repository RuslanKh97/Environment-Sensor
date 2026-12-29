#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <ModbusRTU.h>

#include "secrets.h"   // WIFI_SSID, WIFI_PASS, MQTT_SERVER (copy secrets.example.h to secrets.h)
#define MODBUS_RX 16 
#define MODBUS_TX 17 

WiFiClient espClient;
PubSubClient client(espClient);
ModbusRTU mb;

uint16_t rtuData[3]; 
int nodeToPoll = 1;
unsigned long lastModbusPoll = 0;
unsigned long startTime;
unsigned long lastWifiAttempt = 0;
unsigned long lastMqttAttempt = 0;

struct NodeStatus {
  int totalMisses = 0;
  int inRowMisses = 0;
  bool isOnline = false;
};
NodeStatus status[5]; 

// ================================================================
// SERIAL PRINTING FUNCTION
// ================================================================
void printDataToSerial(int id, float t, float h, float p, float soil, float rain, int detected) {
  Serial.println("\n--- RS485 Incoming Data ---");
  Serial.print("NODE: "); Serial.println(id);
  
  if (id == 1 || id == 4) {
    Serial.printf("SHT31 -> Temp: %.2f C | Hum: %.2f %%\n", t, h);
  } 
  else if (id == 2) {
    Serial.printf("Rain/Soil -> Soil: %.2f %% | Rain: %.2f %% | Status: %s\n", 
                  soil, rain, (detected == 1 ? "RAINING!" : "DRY"));
  } 
  else if (id == 3) {
    Serial.printf("BME280 -> Temp: %.2f C | Hum: %.2f %% | Pres: %.2f hPa\n", t, h, p);
  }
  Serial.println("---------------------------");
}

// ================================================================
// PUBLISH FUNCTIONS
// ================================================================

void publishStandard(int id, float temp, float hum, float press) {
  printDataToSerial(id, temp, hum, press, 0, 0, 0); // Print to Serial Monitor
  if (!client.connected()) return;
  StaticJsonDocument<256> doc;
  doc["deviceID"] = id;
  doc["temp"] = temp;
  doc["hum"] = hum;
  if (press != -999) doc["press"] = press;
  char buffer[256];
  serializeJson(doc, buffer);
  client.publish("esp/slave/data", buffer);
}

void publishNode2(float soil, float rain, int detected) {
  printDataToSerial(2, 0, 0, 0, soil, rain, detected); // Print to Serial Monitor
  if (!client.connected()) return;
  StaticJsonDocument<256> doc;
  doc["deviceID"] = 2;
  doc["soilMoisture"] = soil;
  doc["rainMoisture"] = rain;
  doc["rainDetected"] = detected;
  char buffer[256];
  serializeJson(doc, buffer);
  client.publish("esp/slave/data", buffer);
}

void publishStatus() {
  if (!client.connected()) return;
  StaticJsonDocument<512> doc;
  doc["masterUptime"] = (millis() - startTime) / 1000;
  JsonArray nodes = doc.createNestedArray("nodes");
  for (int i = 1; i <= 4; i++) {
    JsonObject n = nodes.createNestedObject();
    n["id"] = i;
    n["online"] = status[i].isOnline;
    n["totalMiss"] = status[i].totalMisses;
    n["rowMiss"] = status[i].inRowMisses;
  }
  char buffer[512];
  serializeJson(doc, buffer);
  client.publish("esp/master/status", buffer);
}

void handleModbusResult(Modbus::ResultCode event, int id) {
  if (event == Modbus::EX_SUCCESS) {
    status[id].isOnline = true;
    status[id].inRowMisses = 0;
  } else {
    status[id].isOnline = false;
    status[id].totalMisses++;
    status[id].inRowMisses++;
    Serial.printf("[!] NODE %d TIMEOUT! Total Misses: %d | Streak: %d\n", id, status[id].totalMisses, status[id].inRowMisses);
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n[SYSTEM] ESP32 Master Booting...");
  
  startTime = millis();
  Serial2.begin(9600, SERIAL_8N1, MODBUS_RX, MODBUS_TX);
  mb.begin(&Serial2);
  mb.master();
  
  Serial.println("[SYSTEM] Modbus RTU Initialized (9600 baud)");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  client.setServer(MQTT_SERVER, 1883);
}

void loop() {
  mb.task();

  if (WiFi.status() != WL_CONNECTED) {
    if (millis() - lastWifiAttempt > 10000) {
      Serial.println("[WIFI] Reconnecting...");
      WiFi.disconnect(); WiFi.begin(WIFI_SSID, WIFI_PASS);
      lastWifiAttempt = millis();
    }
  } else if (!client.connected()) {
    if (millis() - lastMqttAttempt > 5000) {
      Serial.println("[MQTT] Reconnecting to Broker...");
      if (client.connect("MASTER_BRIDGE")) {
          Serial.println("[MQTT] Connected!");
          client.subscribe("esp/slave/data");
      }
      lastMqttAttempt = millis();
    }
  }
  client.loop();

  if (millis() - lastModbusPoll > 2000) {
    lastModbusPoll = millis();
    publishStatus(); 

    if (!mb.slave()) {
      switch (nodeToPoll) {
        case 1:
          mb.readHreg(1, 100, rtuData, 2, [](Modbus::ResultCode event, uint16_t transactionId, void* data) {
            handleModbusResult(event, 1);
            if (event == Modbus::EX_SUCCESS) publishStandard(1, rtuData[0]/100.0, rtuData[1]/100.0, -999);
            nodeToPoll = 2; return true;
          });
          break;
        case 2:
          mb.readHreg(2, 102, rtuData, 3, [](Modbus::ResultCode event, uint16_t transactionId, void* data) {
            handleModbusResult(event, 2);
            if (event == Modbus::EX_SUCCESS) publishNode2(rtuData[0]/100.0, rtuData[1]/100.0, rtuData[2]);
            nodeToPoll = 3; return true;
          });
          break;
        case 3:
          mb.readHreg(3, 105, rtuData, 3, [](Modbus::ResultCode event, uint16_t transactionId, void* data) {
            handleModbusResult(event, 3);
            if (event == Modbus::EX_SUCCESS) publishStandard(3, rtuData[0]/100.0, rtuData[1]/100.0, (float)rtuData[2]);
            nodeToPoll = 4; return true;
          });
          break;
        case 4:
          mb.readHreg(4, 108, rtuData, 2, [](Modbus::ResultCode event, uint16_t transactionId, void* data) {
            handleModbusResult(event, 4);
            if (event == Modbus::EX_SUCCESS) publishStandard(4, rtuData[0]/100.0, rtuData[1]/100.0, -999);
            nodeToPoll = 1; return true;
          });
          break;
      }
    }
  }
}