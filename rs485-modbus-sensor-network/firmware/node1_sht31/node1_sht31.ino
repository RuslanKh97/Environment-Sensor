#include <ModbusRTU.h>
#include <Wire.h>
#include "Adafruit_SHT31.h"

// --- Pin Definitions ---
#define SHT_SDA       D1   // GPIO 5
#define SHT_SCL       D2   // GPIO 4
#define WATCHDOG_PIN  D5   // GPIO 14
// Note: Modbus uses Hardware TX/RX (GPIO 1 & 3)

ModbusRTU mb;
Adafruit_SHT31 sht31 = Adafruit_SHT31();

unsigned long lastRead = 0;
unsigned long lastHeartbeat = 0;

void setup() {
  // 1. WATCHDOG PIN SETUP
  pinMode(WATCHDOG_PIN, OUTPUT);
  digitalWrite(WATCHDOG_PIN, HIGH);

  // 2. MODBUS HARDWARE SERIAL SETUP
  // Using pins TX (GPIO1) and RX (GPIO3)
  // DISCONNECT MAX3485 WHILE UPLOADING!
  Serial.begin(9600); 
  mb.begin(&Serial); 
  mb.slave(1);
  
  // 3. I2C SENSOR SETUP
  Wire.begin(SHT_SDA, SHT_SCL);
  sht31.begin(0x44);
  
  // 4. MODBUS REGISTERS
  mb.addHreg(100); // Temperature
  mb.addHreg(101); // Humidity
}

void loop() {
  // A. HANDLE MODBUS (The priority task)
  mb.task();
  
  // B. REFRESH SENSOR DATA (Every 2 seconds)
  if (millis() - lastRead > 2000) {
    float t = sht31.readTemperature();
    float h = sht31.readHumidity();
    
    if (!isnan(t) && !isnan(h)) {
      mb.Hreg(100, (uint16_t)(t * 100)); // 25.50 -> 2550
      mb.Hreg(101, (uint16_t)(h * 100)); // 50.12 -> 5012
    }
    lastRead = millis();
  }

  // C. WATCHDOG HEARTBEAT (Every 1 second)
  if (millis() - lastHeartbeat > 1000) {
    digitalWrite(WATCHDOG_PIN, LOW);
    delayMicroseconds(500); // Tiny pulse for ATtiny85
    digitalWrite(WATCHDOG_PIN, HIGH);
    lastHeartbeat = millis();
  }

  yield(); // Keep background WiFi/System tasks alive
}