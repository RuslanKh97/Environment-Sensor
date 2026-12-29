#include <Arduino.h>

const int kickPin = PB0;   // Input from ESP32
const int resetPin = PB1;  // Output to ESP32 reset

const unsigned long timeout = 30000; // 5 sec watchdog

unsigned long lastKick = 0;

void setup() {
  pinMode(kickPin, INPUT_PULLUP);
  pinMode(resetPin, OUTPUT);
  digitalWrite(resetPin, HIGH);  // ESP32 reset inactive
}

void loop() {
  // check if ESP32 kicked
  if (digitalRead(kickPin) == LOW) {
    lastKick = millis();
  }

  // timeout expired?
  if (millis() - lastKick > timeout) {
    // trigger reset
    delay(7000);
    digitalWrite(resetPin, LOW);  // pull ESP32 reset low
    delay(100);                    // short reset pulse
    digitalWrite(resetPin, HIGH);  // release
    lastKick = millis();            // reset timer
  }
}
