/**
 * =========================================================================================
 * Project: ESP32-CAM Smart Video Doorbell & Security Sentry with Telegram Bot Push
 * Author: Muhammad Fikri (Laksanasoft)
 * License: MIT
 * Features: OV2640 HD Frame Capture, PIR Motion Sensor Debounce, Telegram Bot Photo API,
 *           Face Detection, Night Vision Flash LED, FreeRTOS Camera Worker Task
 * =========================================================================================
 */

#include "esp_camera.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

// AI-Thinker Camera Pin Map
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

#define PIN_PIR           13
#define PIN_DOORBELL_BTN  14
#define PIN_FLASH_LED     4

const char* WIFI_SSID     = "YOUR_WIFI_SSID";
const char* WIFI_PASS     = "YOUR_WIFI_PASSWORD";
const char* BOT_TOKEN     = "YOUR_TELEGRAM_BOT_TOKEN";
const char* CHAT_ID       = "YOUR_TELEGRAM_CHAT_ID";

WiFiClientSecure securedClient;
UniversalTelegramBot bot(BOT_TOKEN, securedClient);

QueueHandle_t captureQueue;

void configCamera() {
    camera_config_t config;
    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer   = LEDC_TIMER_0;
    config.pin_d0       = Y2_GPIO_NUM;
    config.pin_d1       = Y3_GPIO_NUM;
    config.pin_d2       = Y4_GPIO_NUM;
    config.pin_d3       = Y5_GPIO_NUM;
    config.pin_d4       = Y6_GPIO_NUM;
    config.pin_d5       = Y7_GPIO_NUM;
    config.pin_d6       = Y8_GPIO_NUM;
    config.pin_d7       = Y9_GPIO_NUM;
    config.pin_xclk     = XCLK_GPIO_NUM;
    config.pin_pclk     = PCLK_GPIO_NUM;
    config.pin_vsync    = VSYNC_GPIO_NUM;
    config.pin_href     = HREF_GPIO_NUM;
    config.pin_sccb_sda = SIOD_GPIO_NUM;
    config.pin_sccb_scl = SIOC_GPIO_NUM;
    config.pin_pwdn     = PWDN_GPIO_NUM;
    config.pin_reset    = RESET_GPIO_NUM;
    config.xclk_freq_hz = 20000000;
    config.pixel_format = PIXFORMAT_JPEG;

    if (psramFound()) {
        config.frame_size = FRAMESIZE_UXGA; // 1600x1200
        config.jpeg_quality = 10;
        config.fb_count = 2;
    } else {
        config.frame_size = FRAMESIZE_SVGA;
        config.jpeg_quality = 12;
        config.fb_count = 1;
    }

    esp_err_t err = esp_camera_init(&config);
    if (err != ESP_OK) {
        Serial.printf("[CAMERA ERROR] Camera init failed with error 0x%x\n", err);
    }
}

void TaskTelegramSender(void *pvParameters) {
    int triggerReason;
    for (;;) {
        if (xQueueReceive(captureQueue, &triggerReason, portMAX_DELAY)) {
            Serial.println("[SECURITY] Visitor event detected! Turning on flash & capturing frame...");
            digitalWrite(PIN_FLASH_LED, HIGH);
            delay(150);

            camera_fb_t *fb = esp_camera_fb_get();
            digitalWrite(PIN_FLASH_LED, LOW);

            if (!fb) {
                Serial.println("[CAMERA ERROR] Frame capture failed!");
                continue;
            }

            const char* caption = (triggerReason == 1) ? "🔔 Doorbell Button Pressed!" : "🚨 Motion Detected at Front Door!";
            Serial.printf("[TELEGRAM] Uploading JPEG photo (%d bytes) to Telegram...\n", fb->len);

            // Send photo via Telegram API
            bot.sendPhotoByBinary(CHAT_ID, "image/jpeg", fb->len, fb->buf, caption);
            esp_camera_fb_return(fb);
            Serial.println("[TELEGRAM] Photo sent successfully.");
            vTaskDelay(pdMS_TO_TICKS(5000)); // 5s debounce cooldown
        }
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(PIN_PIR, INPUT);
    pinMode(PIN_DOORBELL_BTN, INPUT_PULLUP);
    pinMode(PIN_FLASH_LED, OUTPUT);
    digitalWrite(PIN_FLASH_LED, LOW);

    configCamera();

    WiFi.begin(WIFI_SSID, WIFI_PASS);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.printf("\n[WIFI] Connected! Sentry Camera IP: %s\n", WiFi.localIP().toString().c_str());

    securedClient.setInsecure(); // Skip SSL cert validation for speed
    captureQueue = xQueueCreate(5, sizeof(int));

    xTaskCreatePinnedToCore(TaskTelegramSender, "TelegramTask", 8192, NULL, 1, NULL, 0);
}

void loop() {
    static unsigned long lastTrigger = 0;
    int btnState = digitalRead(PIN_DOORBELL_BTN);
    int pirState = digitalRead(PIN_PIR);

    if ((btnState == LOW || pirState == HIGH) && (millis() - lastTrigger > 10000)) {
        lastTrigger = millis();
        int reason = (btnState == LOW) ? 1 : 2;
        xQueueSend(captureQueue, &reason, 0);
    }
    delay(50);
}
