#include <ModbusRTU.h>
#include <Wire.h>
#include "Adafruit_SHT31.h"

// --- Pin Definitions ---
#define SHT_SDA       D1   
#define SHT_SCL       D2   
#define WATCHDOG_PIN  D5   
// Note: Modbus uses Hardware TX/RX (GPIO 1 & 3)

ModbusRTU mb;
Adafruit_SHT31 sht31 = Adafruit_SHT31();

unsigned long lastRead = 0;
unsigned long lastHeartbeat = 0;

void setup() {
  pinMode(WATCHDOG_PIN, OUTPUT);
  digitalWrite(WATCHDOG_PIN, HIGH);

  // 1. Modbus Hardware Serial (TX/RX)
  // DISCONNECT MAX3485 WHILE UPLOADING!
  Serial.begin(9600); 
  mb.begin(&Serial); 
  mb.slave(4); // <--- SLAVE ID 4
  
  // 2. I2C SENSOR SETUP
  Wire.begin(SHT_SDA, SHT_SCL);
  sht31.begin(0x44);
  
  // 3. MODBUS REGISTERS
  mb.addHreg(108); // Temperature
  mb.addHreg(109); // Humidity
}

void loop() {
  mb.task();
  
  // Update data every 2 seconds
  if (millis() - lastRead > 2000) {
    float t = sht31.readTemperature();
    float h = sht31.readHumidity();
    
    if (!isnan(t) && !isnan(h)) {
      mb.Hreg(108, (uint16_t)(t * 100)); // e.g., 26.50 -> 2650
      mb.Hreg(109, (uint16_t)(h * 100));
    }
    lastRead = millis();
  }

  // Watchdog Heartbeat
  if (millis() - lastHeartbeat > 1000) {
    digitalWrite(WATCHDOG_PIN, LOW);
    delayMicroseconds(500);
    digitalWrite(WATCHDOG_PIN, HIGH);
    lastHeartbeat = millis();
  }
  yield();
}