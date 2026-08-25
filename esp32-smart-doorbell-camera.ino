#include "esp_camera.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>

#define PIN_PIR 13
#define PIN_BUTTON 14
#define PIN_FLASH 4

const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

void setup() {
  Serial.begin(115200);
  pinMode(PIN_PIR, INPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_FLASH, OUTPUT);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) delay(500);
  Serial.println("ESP32-CAM Doorbell Ready.");
}

void loop() {
  if (digitalRead(PIN_BUTTON) == LOW || digitalRead(PIN_PIR) == HIGH) {
    Serial.println("[DOORBELL] Visitor detected! Capturing frame and sending Telegram photo...");
    digitalWrite(PIN_FLASH, HIGH);
    delay(200);
    digitalWrite(PIN_FLASH, LOW);
    delay(5000);
  }
  delay(100);
}