#include <ModbusRTU.h>

// ========== PINS ==========
#define HEARTBEAT_PIN 6      // GPIO6 to ATtiny Watchdog
#define SOIL_MOISTURE_PIN 4  // GPIO4 ADC
#define RAIN_SENSOR_PIN 5    // GPIO5 ADC
#define MODBUS_RX 35         // Hardware RX
#define MODBUS_TX 37         // Hardware TX

// ========== CALIBRATION ==========
#define SOIL_DRY_ADC 100
#define SOIL_WET_ADC 3000
#define RAIN_DRY_ADC 100
#define RAIN_WET_ADC 3500

ModbusRTU mb;

unsigned long lastRead = 0;
unsigned long lastHeartbeat = 0;

// --- Sensor Processing Logic ---
float getSoilPercent() {
  int raw = analogRead(SOIL_MOISTURE_PIN);
  float val = 100.0 * (float)(raw - SOIL_DRY_ADC) / (SOIL_WET_ADC - SOIL_DRY_ADC);
  return constrain(val, 0.0, 100.0);
}

float getRainPercent() {
  int raw = analogRead(RAIN_SENSOR_PIN);
  float val = 100.0 * (float)(raw - RAIN_DRY_ADC) / (RAIN_WET_ADC - RAIN_DRY_ADC);
  return constrain(val, 0.0, 100.0);
}

void setup() {
  // 1. Hardware Watchdog
  pinMode(HEARTBEAT_PIN, OUTPUT);
  digitalWrite(HEARTBEAT_PIN, HIGH);

  // 2. Modbus Setup (Hardware Serial 1)
  // S2 Mini uses Serial1 for custom pins
  Serial1.begin(9600, SERIAL_8N1, MODBUS_RX, MODBUS_TX);
  mb.begin(&Serial1);
  mb.slave(2); // THIS IS NODE ID 2

  // 3. Define Registers
  mb.addHreg(102); // Soil Moisture
  mb.addHreg(103); // Rain Percentage
  mb.addHreg(104); // Rain Detected (Boolean)

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
}

void loop() {
  mb.task(); // Handle Master requests

  // Heartbeat to ATtiny85
  if (millis() - lastHeartbeat > 1000) {
    digitalWrite(HEARTBEAT_PIN, LOW);
    delayMicroseconds(500);
    digitalWrite(HEARTBEAT_PIN, HIGH);
    lastHeartbeat = millis();
  }

  // Update sensor data every 2 seconds
  if (millis() - lastRead > 2000) {
    float s = getSoilPercent();
    float r = getRainPercent();
    
    mb.Hreg(102, (uint16_t)(s * 100)); // Store 55.5% as 5550
    mb.Hreg(103, (uint16_t)(r * 100));
    
    // Simple combined rain detection logic
    bool detected = (r > 20.0 || s > 80.0); 
    mb.Hreg(104, detected ? 1 : 0);
    
    lastRead = millis();
  }
  yield();
}