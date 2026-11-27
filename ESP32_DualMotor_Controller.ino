#include <WiFi.h>
#include "config.h"
#include "motor.h"
#include "controller.h"
#include "elevator.h"
#include "servo.h"
#include "door.h"
#include "servo_c.h"
#include "web.h"

static unsigned long lastWifiAttempt = 0;
static unsigned long lastWifiCheck = 0;
static bool wifiMessagePrinted = false;

void connectWiFi() {
  WiFi.persistent(false);   // 連線資訊不寫入 NVS，減少 flash 磨損與重連延遲
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);     // 關閉數據機睡眠：降低網頁控制的延遲與抖動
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
  initServoC();

  initController();
  connectWiFi();
  setupWebServer();

  Serial.println("System ready.");
}

void loop() {
  updateController();
  handleWebClient();

  // 主迴圈自由運轉（不使用固定 delay）：
  // PS4 / 網頁 / 電梯事件的處理延遲由 ~10ms 降至 1ms 以內（反應速率優化）。
  // Wi-Fi 狀態檢查改為每 1 秒一次，減少每圈固定開銷（穩定性優化）。
  unsigned long now = millis();
  if (now - lastWifiCheck >= 1000) {
    lastWifiCheck = now;

    if (WiFi.status() != WL_CONNECTED) {
      wifiMessagePrinted = false;

      if (now - lastWifiAttempt >= 10000) {
        lastWifiAttempt = now;
        Serial.println("Wi-Fi disconnected. Reconnecting...");
        WiFi.reconnect();
      }
    } else if (!wifiMessagePrinted) {
      wifiMessagePrinted = true;
      Serial.println("Wi-Fi Connected!");
      Serial.print("ESP32 IP: ");
      Serial.println(WiFi.localIP());
    }
  }
}
