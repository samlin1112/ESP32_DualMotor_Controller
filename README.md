# ESP32 Dual Motor Controller

## 檔案結構

- `ESP32_DualMotor_Controller.ino`：主程式，負責 setup、loop、Wi-Fi。
- `config.h`：Wi-Fi、馬達腳位、搖桿參數。
- `motor.h / motor.cpp`：DRV8833 雙馬達 PWM 控制。
- `controller.h / controller.cpp`：Bluepad32、PS4、控制權仲裁、網頁定速。
- `web.h / web.cpp`：網頁介面與 HTTP 路由。

## 使用方式

1. 將整個 `ESP32_DualMotor_Controller` 資料夾放進 Arduino sketchbook。
2. 使用 Arduino IDE 開啟 `ESP32_DualMotor_Controller.ino`。
3. 在 `config.h` 修改 `WIFI_SSID` 和 `WIFI_PASSWORD`。
4. 確認已安裝 ESP32 板卡支援，以及 Bluepad32 library。
5. 選擇正確的 ESP32 開發板與序列埠後編譯、上傳。
6. 開啟序列監控視窗（115200 baud），取得 ESP32 IP。

## 定速行為

- 網頁輸入 0~255 後啟用定速，並預設前進。
- PS4 接管時，搖桿控制方向，輸出幅度使用設定的固定 PWM。
- PS4 放開搖桿時，恢復網頁最後一次設定的馬達輸出。
- 網頁方向按鈕在定速模式下沿用固定 PWM。
- 網頁「停止」會停止馬達，但不會清除定速設定。
- 網頁「取消定速」會清除定速並停止馬達；PS4 之後可使用一般比例式油門。

## 注意

這裡的定速是固定 PWM，不是閉迴路 RPM 定速。若要維持實際轉速，需要馬達編碼器與 PID 回授。
