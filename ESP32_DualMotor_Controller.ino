#include <WiFi.h>
#include "config.h"
#include "motor.h"
#include "controller.h"
#include "elevator.h"
#include "servo.h"
#include "door.h"
#include "web.h"

unsigned long lastWifiAttempt = 0;
bool wifiMessagePrinted = false;

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.println("Connecting Wi-Fi...");
}

void setup() {
  Serial.begin(115200);

  initMotors();
  stopMotors();

  initElevator();
  initServo();
  initDoor();

  initController();
  connectWiFi();
  setupWebServer();

  Serial.println("System ready.");
}

void loop() {
  updateController();
  handleWebClient();

  if (WiFi.status() != WL_CONNECTED) {
    wifiMessagePrinted = false;

    if (millis() - lastWifiAttempt >= 10000) {
      lastWifiAttempt = millis();
      Serial.println("Wi-Fi disconnected. Reconnecting...");
      WiFi.reconnect();
    }
  } else if (!wifiMessagePrinted) {
    wifiMessagePrinted = true;
    Serial.println("Wi-Fi Connected!");
    Serial.print("ESP32 IP: ");
    Serial.println(WiFi.localIP());
  }

  delay(10);
}
