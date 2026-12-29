#include <SoftwareSerial.h>
#include <ModbusRTU.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>

// --- Pin Definitions ---
#define MODBUS_RX    D6    
#define MODBUS_TX    D7    
#define WATCHDOG_PIN D5    
#define PIN_SDA      D2 
#define PIN_SCL      D1 

SoftwareSerial S(MODBUS_RX, MODBUS_TX);
ModbusRTU mb;
Adafruit_BME280 bme; 

unsigned long lastRead = 0;
unsigned long lastHeartbeat = 0;

void setup() {
  // Watchdog pin setup
  pinMode(WATCHDOG_PIN, OUTPUT);
  digitalWrite(WATCHDOG_PIN, HIGH);

  // 1. Start I2C FIRST (D2 = SDA, D1 = SCL on this board)
  Wire.begin(PIN_SDA, PIN_SCL);

  // 2. Initialize BME280 with the &Wire pointer (CRITICAL)
  if (!bme.begin(0x76, &Wire)) {
    // If it fails, try 0x77
    bme.begin(0x77, &Wire);
  }

  // 3. Modbus Setup
  S.begin(9600); 
  mb.begin(&S); 
  mb.slave(3); // Node 3
  
  // 4. Register mapping
  mb.addHreg(105); // Temp
  mb.addHreg(106); // Hum
  mb.addHreg(107); // Press
}

void loop() {
  // Priority 1: Handle Master requests
  mb.task();
  
  // Priority 2: Update sensor values every 2 seconds
  if (millis() - lastRead > 2000) {
    float t = bme.readTemperature();
    float h = bme.readHumidity();
    float p = bme.readPressure() / 100.0F;
    
    // Only update registers if the reading is valid
    if (!isnan(t) && t != 0.00) {
      mb.Hreg(105, (uint16_t)(t * 100));
      mb.Hreg(106, (uint16_t)(h * 100));
      mb.Hreg(107, (uint16_t)p);
    }
    lastRead = millis();
  }

  // Priority 3: Watchdog Heartbeat
  if (millis() - lastHeartbeat > 1000) {
    digitalWrite(WATCHDOG_PIN, !digitalRead(WATCHDOG_PIN)); 
    lastHeartbeat = millis();
  }

  yield(); // Allow ESP8266 background functions to run
}