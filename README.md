# ESP32 雙馬達控制器（ESP32 Dual Motor Controller）

本文件是本專案的長期開發交接文件。目標：讓新加入的 Cline 在未讀先前對話的情況下，僅靠本文件即可理解目前程式狀態並繼續開發。

> 重要約束：本 README 只記錄程式中**實際已實作**的行為。未實作功能不得列為已完成；硬體接線未由程式可判定者，文件不自行推測。

---

## 1. 專案簡介

- 專案路徑：`C:\Users\DEMO_223828\Documents\Arduino\ESP32_DualMotor_Controller`
- 主程式：`ESP32_DualMotor_Controller.ino`
- 程式語言：Arduino/C++（ESP32）
- 功能摘要：
  - ESP32 連接 Wi-Fi (STA 模式)，啟動 HTTP WebServer（port 80）供手機控制。
  - 透過 Bluepad32/Bluetooth 連接 PS4 控制器，進行混合/差速方向控制。
  - 控制 2 顆 DC 馬達（左/右）via DRV8833 4 路 IN 腳位 PWM。
  - 支援網頁定速（fixed speed，0~255 PWM）與方向控制。
  - 網頁控制與 PS4 控制權仲裁，避免 PS4 小幅抖動覆蓋網頁指令。
  - 電梯「上升／下降」按住持續升降、放開即停；「塔頂／地板」自動定位僅保留為 HTTP API（`/elev-top`／`/elev-floor`，網頁已不掛載按鈕）；手動升降一律重置虛擬位置為塔頂。
- 目前 **沒有** 編碼器、PID、RPM 閉迴路速度控制；所謂「定速」為固定 PWM。電梯亦無實體位置回饋，虛擬位置純以時間推算。
- 伺服馬達 A（掃把）：Web「旋轉 A」執行 0°→130°→0°（每段 500ms，結束停在 0°），Web「強制 90°」移到 90° 後固定；PS4 Cross 鈕觸發同一旋轉序列。兩指令互相中斷。
- 已新增伺服馬達 C「左右移動」控制（Web 左移/右移按鈕 + PS4 十字鍵 D-pad 左/右），按左／右移到端點後停留 `SERVO_C_RETURN_HOLD_MS` 再自動回到 `SERVO_C_FORCE_ANGLE`；Web 另有「強制 90°」按鈕，移到該角度後固定，直到下一次指令。
- 已新增 Web「堆塔」自動序列（`/stack`，非阻塞）：伺服 A 旋轉一次 → 電梯上升 → 伺服 C 右移 → 電梯下降 → 停止電梯 → 伺服 C 左移；各段時間在 `config.h` 的 `STACK_*_MS` 調整。
- 已新增 Web「送上去」自動序列（`/send-up`，非阻塞）：伺服 A 旋轉一次 → 電梯上升 → 停止電梯；與「堆塔」共用同一狀態機，不執行伺服 C 右移／左移與電梯下降。
- 腳位/角度/時間為待硬體驗證的預設值，請依實際接線與 `config.h` 調整。

Git：

- 分支：`main`
- 最新提交：`98429aa feat: Control the wheels`

---

## 2. ESP32 硬體與開發環境

### 2.1 已知硬體（只能確認的項目）

| 項目 | 狀態 |
|------|------|
| 主控 | ESP32（程式以 ESP32 Arduino 核心編譯；具體模組型號以實際硬體為準） |
| 驅動器 | DRV8833 雙 H-bridge（程式註解與設計如此命名） |
| 馬達 | 2 顆 DC 馬達：左馬達、右馬達 |
| 手把 | PS4 DualShock 4（Bluepad32 over Bluetooth） |
| 通訊 | Wi-Fi 2.4G STA、HTTP port 80 |
| 序列埠 | 115200 baud |
| 編碼器/传感器 | 無 |
| 伺服馬達 A | ESP32Servo，GPIO 32 預設；尚未硬體驗證 |

注意：DRV8833 的電源、STBY、VM/VCC、馬達接線、PS4 pairing 的硬體細節 **不由程式碼提供**，請以實際組裝圖為準，不要從本 README 推測。

### 2.2 開發主機與工具

| 項目 | 版本 / 說明 |
|------|-------------|
| OS | Windows (`win32`) |
| IDE | Arduino IDE 2.3.10 |
| Arduino CLI | 1.5.1（IDE 內建） |
| Board package（必須） | `esp32-bluepad32:esp32` 4.1.0 |
| ESP32 core（另外安裝） | `esp32:esp32` 3.3.12（本專案 PS4 功能請用 bluepad32 package） |
| 內建函式庫 | `Bluepad32_ESP32` 3.7.0（提供 `Bluepad32.h`） |
| 內建函式庫 | `WiFi`, `WebServer` |
| 使用者函式庫 | `PS4Bluepad32` 1.0.1（**目前原始碼未 `#include`，未使用**） |
| 使用者函式庫 | `ESP32Servo` 3.2.1（`servo.cpp` 已使用） |
| 驗證用 FQBN | `esp32-bluepad32:esp32:esp32`（ESP32 Dev Module） |
| 序列監控 baud | 115200 |

---

## 3. 專案目錄與重要檔案

```text
ESP32_DualMotor_Controller/
├─ ESP32_DualMotor_Controller.ino   # 主程式：setup/loop、Wi-Fi 連線與重連
├─ config.h                          # Wi-Fi、DRV8833 腳位、搖桿閾值、PWM 上限、伺服 A/B 參數
├─ motor.h / motor.cpp                # DRV8833 雙馬達 PWM 控制
├─ elevator.h / elevator.cpp          # Web 電梯控制狀態機
├─ servo.h / servo.cpp               # Servo A 旋轉/恢復狀態機
├─ door.h / door.cpp                  # 伺服馬達 B 門控制（開/關）
├─ servo_c.h / servo_c.cpp            # 伺服馬達 C 左右移動（固定角度）控制
├─ controller.h / controller.cpp     # Bluepad32 PS4、控制權仲裁、網頁定速、伺服 A/B/C 按鍵
├─ web.h / web.cpp                    # HTML 介面與 HTTP route
├─ README.md                          # 本文件
└─ .git/                              # 版本控制
```

檔案說明：

- `ESP32_DualMotor_Controller.ino`
  - `setup()`：`initMotors()` → `stopMotors()` → `initElevator()` → `initServo()` → `initDoor()` → `initController()` → `connectWiFi()` → `setupWebServer()`。
  - `loop()`：`updateController()` → `handleWebClient()` → Wi-Fi 狀態檢查（每 1 秒一次；斷線時每 10 秒重連）。主迴圈無固定 `delay`，自由運轉。

- `config.h`
  - Wi-Fi SSID/PASSWORD（目前檔案內含實際憑證，提交/分享前自行評估）。
  - 馬達 IN 腳位。
  - 搖桿參數與 PWM 上限。

- `motor.h / motor.cpp`
  - ESP32 `analogWrite` 8-bit 控制。
  - `initMotors()` 設定 `analogWriteResolution(8)` 並初始化 4 腳為 OUTPUT。
  - `setMotor()` 實作方向與 PWM；速度 0 時為滑行停止 (coast)。

- `controller.h / controller.cpp`
  - PS4 連線事件、控制權仲裁、網頁定速、PS4 比例/定速油門。

- `web.h / web.cpp`
  - 建立 port 80 HTTP server、route、嵌入式 HTML。

- `.git/` 內容：單一提交 `98429aa`（`main`）。

---
## 4. Web 與 ESP32 通訊架構

### 4.1 網路流程

1. ESP32 boot 後 `WiFi.mode(WIFI_STA)`，`WiFi.begin(WIFI_SSID, WIFI_PASSWORD)`。
2. 連線成功後由序列埠印出 `ESP32 IP: x.x.x.x`。
3. `setupWebServer()` 啟動 `WebServer server(80)` 並註冊 routes。
4. `loop()` 每次呼叫 `handleWebClient()` → `server.handleClient()`。
5. Wi-Fi 斷線時 `wifiMessagePrinted=false`，每 10 秒 `WiFi.reconnect()`。
   - `connectWiFi()` 另設定 `WiFi.persistent(false)`（不寫 NVS）與 `WiFi.setSleep(true)`（允許 WiFi modem sleep）。
     - **必須保持 `setSleep(true)`**：Bluepad32 啟動 BT 後，ESP-IDF 規定 WiFi+BT 共存時不可關閉 modem sleep；設 `false` 會印 `wifi:Error! Should enable WiFi modem sleep when both WiFi and Bluetooth are enabled!!!!!!` 並 `abort()` → 開機無限重啟（2026-11-27 實機復現，見 13.12）。
   - Wi-Fi 連線狀態每 1 秒檢查一次（非每圈檢查）。

### 4.2 應用層協定

- 純 HTTP/1.x，Browser 與 ESP32 之間使用 **HTTP GET**。
- 無 WebSocket、無背景輪詢；狀態更新仍由 HTTP 回傳的 HTML 提供。
- 方向與電梯的「按住」按鈕使用 `fetch()` 送 GET：`pointerdown` 送出一次指令讓馬達持續運轉，
  `pointerup` / `pointercancel` / `blur` / 分頁隱藏時送出放開指令；其他連結仍由 `href` 觸發。
  - 方向按鈕放開送 `/stop`（停車輪）；電梯「上升／下降」按鈕用 `data-release="/elev-stop"` 只停電梯，
    避免放開電梯時誤停 PS4 正在控制的車輪。
  - 電梯「塔頂／地板」自動定位仍為一般 GET API（非 `hold`），但網頁已移除這兩個按鈕；
    若由外部呼叫，仍由 firmware 的 `updateElevator()` 非阻塞推進至定位後自動停車。
- HTML 由 `getHTML()` 每次請求重新產生，替換 token：
  - `%MODE%`：控制來源顯示文字
  - `%SPEED%`：目前 fixed speed
  - `%SPEED_STATUS%`：啟用中 / 已取消

### 4.3 HTTP Route 對照

| Method | Path | handler 行為 |
|--------|------|--------------|
| GET | `/` | 回傳首頁 HTML |
| GET | `/speed?speed=<0..255>` | 驗證數值（只接受非負整數字元），呼叫 `setFixedSpeed()`，回頁 |
| GET | `/cancel-speed` | `cancelFixedSpeed()`，回頁 |
| GET | `/forward` | `webCommand(255, 255)` |
| GET | `/backward` | `webCommand(-255, -255)` |
| GET | `/left` | `webCommand(-255, 255)` |
| GET | `/right` | `webCommand(255, -255)` |
| GET | `/stop` | `webCommand(0, 0)` + `elevatorStop()`（放開按住按鈕時由前端送出） |
| GET | `/elev-top-hold` | 「上升」按住：先重置虚拟位置為塔頂再持續上升（`elevatorWebHoldUp()`，至放開或 `/elev-stop`） |
| GET | `/elev-floor-hold` | 「下降」按住：先重置虚拟位置為塔頂再持續下降（`elevatorWebHoldDown()`，至放開或 `/elev-stop`） |
| GET | `/elev-stop` | 電梯立即停止（優先權最高，同時解除「電梯維持」與自動定位；若在自動定位中停止，虚拟位置保留目前推估值） |
| GET | `/elev-top` | 「塔頂」：依虚拟位置自動上升直到塔頂後停止（非阻塞，由 `updateElevator()` 推進；僅 API，網頁無按鈕） |
| GET | `/elev-floor` | 「地板」：依虚拟位置自動下降直到地板後停止（非阻塞；僅 API，網頁無按鈕） |
| GET | `/elev-hold` | 「電梯維持」：先重置虚拟位置為塔頂再閂鎖慢速上升（放開仍維持；按「下降」或「停止」才解除） |
| GET | `/servo-a` | 伺服馬達 A 旋轉序列 0° → 130° → 0°（每段 500ms，結束停在 0°） |
| GET | `/servo-a-90` | 伺服馬達 A 強制移到 90° 並固定，直到下一次指令 |
| GET | `/door-open` | 開門（servo B → `SERVO_B_OPEN_ANGLE`） |
| GET | `/door-close` | 關門（servo B → `SERVO_B_HOME_ANGLE`） |
| GET | `/servo-c-left` | 伺服馬達 C 移到左側固定角度 |
| GET | `/servo-c-right` | 伺服馬達 C 移到右側固定角度 |
| GET | `/servo-c-90` | 伺服馬達 C 強制移到 `SERVO_C_FORCE_ANGLE`（目前 60°）並固定，直到下一次指令 |
| GET | `/servo-c-test` | 伺服馬達 C 自我測試：90° → 左 → 右 → `SERVO_C_FORCE_ANGLE`（每步 1.5 秒，非阻塞） |
| GET | `/servo-c-cal` | 伺服馬達 C 脉寬校准：600/900/1200/1500/1800/2100/2400us 逐段輸出（每步 1.5 秒，非阻塞） |
| GET | `/stack` | 堆塔序列：伺服 A 旋轉 → 電梯上升 → 伺服 C 右移 → 電梯下降 → 停止 → 伺服 C 左移（非阻塞，由 `updateStack()` 推進） |
| GET | `/send-up` | 送上去序列：伺服 A 旋轉 → 電梯上升 → 停止（只做前兩步驟，共用 `updateStack()`） |

### 4.4 控制資料流（Web）

Browser button → HTTP GET → `webCommand(left,right)` → `recordWebBaseline()` → `applyWebSpeed()` → `updateControl(WEB, webLeft, webRight)` → `setMotors()` → DRV8833 PWM。

Web 定速時，方向指令會被 `applyWebSpeed()` 縮放到 `fixedSpeed` 幅度；網頁 fixed speed 及 mode 儲存在 controller 模組 static state。

### 4.5 通訊注意事項

- 無授權/認證機制；任何同網段裝置可存取。
- 頁面每次 reload 才更新狀態，非即時。
- 重複點擊連結/重新整理會重送指令。
- 無 REST JSON API；前端為伺服器端渲染。

---

## 5. 手把輸入及控制方式

### 5.1 連線管理

- `initController()` 呼叫 `BP32.setup(&onConnectedController, &onDisconnectedController)`。
- 全域單一手把指標 `static ControllerPtr myController`。
- 連線時：
  - `myController = ctl`
  - 記錄 `webBaseX = applyDeadZone(ctl->axisX())`
  - 記錄 `webBaseY = applyDeadZone(ctl->axisY())`
  - Serial 印出 `PS4 CONNECTED!`
- 斷線時：
  - 若為目前控制的手把：`myController = nullptr`
  - 若斷線前為 `BLUETOOTH` 控制：
    - 若定速啟用：恢復 `WEB` 模式輸出 `webLeft/webRight`
    - 否則停止馬達、`controlMode = NONE`

### 5.2 主迴圈更新

- `updateController()` 每 loop 呼叫：
  1. `BP32.update()`（處理藍牙事件）
  2. `handlePS4()`

### 5.3 軸向處理

- 控制值：`x = applyDeadZoneRemap(axisX())`、`y = applyDeadZoneRemap(axisY())`。
- dead zone：`JOYSTICK_DEAD_ZONE = 35`，低於此值視為 0。
- 線性重映射：|value| ∈ [35, 511] 線性映射到 [0, 511]，越過死區不再產生速度突跳，小幅操作的速度解析度更細。
- WEB 接管判定另讀取原始軸值 `axisX()/axisY()`，與 `webBaseX/webBaseY`（記錄時僅做死區歸零）比較位移量。

### 5.4 控制權切入 / WEB接管邏輯

若目前為 `WEB` 模式：

- 若重映射後 `x==0 && y==0`（搖桿在死區內）：不操作（等待）。
- 若原始軸值與 `webBaseX/webBaseY` 的位移量未超過 `TAKEOVER_THRESHOLD = 45`：不接管。
- 否則 PS4 接管並進入 `BLUETOOTH`。

### 5.5 PS4 放開搖桿

若 `x==0 && y==0`：

- 若之前為 `BLUETOOTH`：停止馬達、`controlMode = NONE`（不論定速是否啟用，皆停止）。

### 5.6 混合控制運算

```cpp
int throttle = -y;   // 上推為前進
int turn     = x;
int left  = throttle + turn;
int right = throttle - turn;
```

- `maxValue = max(abs(left), abs(right))`。
- 若 `maxValue == 0`，不輸出。

### 5.7 一般模式（非定速）

```cpp
if (maxValue > 512) {
  left  = left  * 512 / maxValue;
  right = right * 512 / maxValue;
}
left  = left  * MOTOR_PWM_MAX / 512;
right = right * MOTOR_PWM_MAX / 512;
```

PWM 上限 255。

### 5.8 定速模式（fixed speed 啟用）

```cpp
left  = left  * fixedSpeed / maxValue;
right = right * fixedSpeed / maxValue;
```

搖桿只決定方向，速度幅度為 `fixedSpeed`（網頁設定 0~255）。

---
## 6. GPIO 腳位配置

來源：`config.h`。

| 常數 | GPIO | 用途 |
|------|------|------|
| `MOTOR_LEFT_IN1` | 5 | 左馬達 DRV8833 IN1 |
| `MOTOR_LEFT_IN2` | 18 | 左馬達 DRV8833 IN2 |
| `MOTOR_RIGHT_IN1` | 19 | 右馬達 DRV8833 IN1 |
| `MOTOR_RIGHT_IN2` | 21 | 右馬達 DRV8833 IN2 |

其他：

- PWM 解析度：`analogWriteResolution(8)`（0~255）。
- 序列埠：GPIO 不由本專案明確指定（使用預設 USB/UART）。
- 伺服馬達 A PWM pin：`SERVO_A_PIN=32`（預設，尚未驗證）。
- 伺服馬達 B（門）PWM pin：`SERVO_B_PIN=33`（預設，尚未驗證）。
- 伺服馬達 C（左右移動）PWM pin：`SERVO_C_PIN=13`（預設，尚未驗證）。
- Wi-Fi/BT 無外部 GPIO。

請勿在文件/尚未驗證時修改以上腳位；任何 GPIO 變動都要記錄於開發交接紀錄。

---

## 7. 馬達、伺服馬達及驅動器配置

### 7.1 DC 馬達控制

- 2 顆馬達：左、右。
- 驅動器：DRV8833（每馬達 2 路 IN）。
- 控制函式：
  - `initMotors()`：設定 `analogWriteResolution(8)`，以 `initDcMotorPins()` 初始化 4 腳（OUTPUT + 先輸出 0%），再呼叫 `analogWriteFrequency(MOTOR_PWM_FREQUENCY_HZ)` 統一設定 PWM 頻率（此 core 為全域設定，套用到所有 analogWrite 通道，含之後新增的電梯通道）。
  - `initDcMotorPins(pin1, pin2)`：共用 DC 馬達 PWM 腳位初始化（電梯馬達同樣使用，見 7.4）。
  - PWM 頻率：`MOTOR_PWM_FREQUENCY_HZ = 20000`（20kHz，消除低速可聞嘯叫、小 PWM 輸出較平順）；設 0 可還原 core 預設（約 1kHz）。
  - `setMotor(pin1, pin2, speed)`：`speed` 範圍 `-255..255`
    - `speed > 0`：`analogWrite(pin1, speed)`、`analogWrite(pin2, 0)`
    - `speed < 0`：`analogWrite(pin1, 0)`、`analogWrite(pin2, -speed)`
    - `speed == 0`：兩路皆 0（滑行停止，不是剎車）
  - `setMotors(left,right)`
  - `stopMotors()`：`setMotors(0,0)`
- 馬達輸出範圍：`-MOTOR_PWM_MAX..MOTOR_PWM_MAX` (`-255..255`)
- DB/死區處理：controller 協調 PWM，motor 模組只負責 PWM。

### 7.2 伺服馬達 A（掃把）

- 伺服馬達 A 控制（`servo.h` / `servo.cpp`），使用 `ESP32Servo`，預設腳位 `SERVO_A_PIN=32`（**未驗證**）。
- 兩種指令，皆非阻塞且互相中斷：
  - **旋轉**（Web `/servo-a`、PS4 Cross）：序列 `SERVO_A_HOME_ANGLE(0°)` → `SERVO_A_ROTATE_ANGLE(130°)` → `0°`，每一步維持 `SERVO_A_HOLD_TIME_MS=500` ms，結束後停在 `0°`。
  - **強制 90°**（Web `/servo-a-90`）：移到 `SERVO_A_FORCE_ANGLE(90°)` 並固定，不自動復原；再按旋轉即離開 90° 並執行上述序列。
- 在 90° 固定中按旋轉、或旋轉進行中按 90°，都會立即覆寫目前動作與狀態（不等待原序列結束）。
- `updateServo()` 只在旋轉序列進行時推進；固定在 90° 時不動作。
- 來源碼 `servoSource`（0=NONE, 1=WEB, 2=PS4）；`isServoABusy()` 只在旋轉序列期間為 true。

### 7.3 門（Servo B）

- 已新增門控制（`door.h` / `door.cpp`），使用 servo 馬達 B。
- 預設腳位 `SERVO_B_PIN=33`、關門角度 `SERVO_B_HOME_ANGLE=0`、開門角度 `SERVO_B_OPEN_ANGLE=120`（**未驗證**）。
- Web 新增 `/door-open`、`/door-close` 與「開門」「關門」按鈕。
- PS4 使用 Square (`x`) 或 R1 開門；Circle (`b`) 或 L1 關門（邊緣觸發），呼叫 `doorOpen(2)` / `doorClose(2)`。
- 門控制只寫入 servo 角度，不影響 DC 馬達/elevator 行為。
- 觸發來源：Web (`/servo-a`) 與 PS4 Cross 鈕。
- 可能佔用 ESP32 PWM/LEDC 資源，需實機驗證與 DC 馬達 PWM 不衝突。

### 7.4 電梯（Elevator）

- GPIO `ELEVATOR_IN1 = 25`、`ELEVATOR_IN2 = 26`（**未驗證**）。
- 初始化改用 `initDcMotorPins()`（與車輪馬達相同的 PWM 頻率與開機 0% 輸出）。
- **手動升降（直接控制）**：按住上升就上升、按住下降就下降，放開即停止；行為與車輪馬達一致。
  - PS4 右搖桿：上推上升、下推下降，速度依搖桿幅度；回死區即停止（無軟限位）。每次呼叫 `elevatorSetUp/Down()` 皆把虛擬位置重置為塔頂。
  - Web「上升／下降」按住按鈕（`data-cmd="/elev-top-hold"`／`"/elev-floor-hold"`）：與車輪相同的 `hold` 機制，按住送一次指令持續運轉，放開時前端送 `/elev-stop`（只停電梯，不影響車輪）；按下時先把虛擬位置重置為塔頂。另保留「停止」按鈕 `/elev-stop`。
  - `ELEVATOR_SPEED = 220`（PWM）為 Web 按住升降與自動定位的固定輸出；「電梯維持」使用獨立且較慢的 `ELEVATOR_HOLD_SPEED = 250`；無編碼器/PID。
  - Web「電梯維持」（`/elev-hold`）：一般點擊按鈕（非 `hold`），按一次呼叫 `elevatorWebHoldLatch()` 即閂鎖慢速上升；放開按鈕**不會**送停止指令，PWM 輸出持續存在，直到按下「下降」（`elevatorWebHoldDown()`）或任何停止（`elevatorStop()`）才解除。來源仍為 WEB(1)，不改變 PS4 仲裁；按下時同樣把虚拟位置重置為塔頂。
- **虛擬位置與自動定位**（本次新增，假設運轉速度穩定）：
  - 虛擬位置以時間線性推算：`0` = 地板、`ELEVATOR_RUN_TIME_MS`（預設 2000ms，未驗證）= 塔頂；開機初始化為塔頂。
  - `/elev-top`（→ `elevatorMoveToTop()`）與 `/elev-floor`（→ `elevatorMoveToFloor()`）：呼叫即分別自動上升／下降直到虚拟位置到達塔頂／地板後停止，為一般 GET API（非 `hold`）；**網頁已移除這兩個按鈕**，但 API 與 firmware 行為保留。
  - 由 `updateElevator()` 每圈非阻塞推進，抵達時精確落在目標並呼叫 `elevatorStop()`；使用 `(long)(millis() - at)` 寫法可跨越 `millis()` 溢位。
  - **重置規則**：任何手動升降（上升／下降／電梯維持／PS4 右搖桿）皆呼叫 `elevatorResetVirtualPositionToTop()`，取消進行中的自動定位並把虚拟位置設為塔頂——假設操作者已手動回到塔頂才再次使用自動定位，避免機構位置與時間位置不一致。
  - 在自動定位中按「停止」或 `/stop` 會中止定位，但**保留目前推估位置**（不重置），故下次按塔頂／地板會從該處繼續。PS4 右搖桿接管亦屬手動操作，會重置為塔頂。
  - 堆塔／送上去序列呼叫 `elevatorWebHoldUp/Down()` 時不重置虚拟位置，序列行為完全不變；若序列介入正在進行的自動定位，只取消定位並保留推估值。
  - 舊路由 `/elev-ladder`、`/elev-up`、`/elev-down` 仍為已移除狀態。
- PS4 與 Web 透過 `elevatorSource`（0=NONE, 1=WEB, 2=PS4）仲裁：Web 來源不會被已連線且位於死區的 PS4 右搖桿誤停；PS4 右搖桿可接管 Web 按住／自動定位中的電梯。
- **Serial 診斷**：`elevator.cpp` 在來源/方向/幅度改變、自動定位開始/抵達/取消、虚拟位置重置或停止時印 `[ELEV]` 前綴訊息；僅狀態改變時列印（除 PWM 輸出節流 150ms），不影響主迴圈反應速度。

### 7.5 伺服馬達 C（左右移動）

- 已新增伺服馬達 C「左右移動」控制（`servo_c.h` / `servo_c.cpp`），使用 `ESP32Servo`。
- 預設腳位 `SERVO_C_PIN=13`（**未驗證**）。角度與脉寬已解耦：邏輯角度 `SERVO_C_LEFT_ANGLE=0` / `SERVO_C_RIGHT_ANGLE=110`（目前值），實際脉寬由 `SERVO_C_LEFT_PULSE_US=600` / `SERVO_C_RIGHT_PULSE_US=2400` 決定（**均未驗證**）。
  - 原因：實測 1000~2000us 時 Serial 正確印出 angle=0/180，但伺服只走 90°；代表這顆一般 180° 伺服的完整行程需要更寬的脉寬跨度。故 attach 範圍放寬到 `SERVO_C_ATTACH_MIN_PULSE_US=500` / `MAX=2500`（ESP32Servo 硬極限），再從 600/2400us（約 162°）安全起點校準，避免直接推到 500/2500us 機械終點堵轉。
  - `servoCWrite()` 改用 `writeMicroseconds()` 直接輸出換算後的脉寬，不再用 `write(angle)` 的內建 0~180→min/max 映射。
- 行為：**左右移動後自動回中**。按「左」移到左端點脉寬、按「右」移到右端點脉寬，停留 `SERVO_C_RETURN_HOLD_MS=800` ms 讓伺服實際轉到位後，**自動回到 `SERVO_C_FORCE_ANGLE`（目前 60°）**；開機初始化仍停在左端點。任何觸發來源（Web 按鈕／PS4 D-pad／堆塔序列）皆適用，重複按同一或不同方向會以最後一次為準重新計時。
  - 實作於 `servo_c.cpp` 單一入口（`servoMoveLeft()` / `servoMoveRight()` 觸發、`updateServoC()` 非阻塞推進），故 Web、PS4、堆塔序列全部涵蓋，不需逐處改呼叫端。計時用 `(long)(millis() - at) < 0` 寫法，可跨越 `millis()` 溢位；回中時沿用原觸發來源碼。
  - 自我測試／脉寬校准（`servoCTest()` / `servoCCalibration()`）與「強制中間」啟動時會取消尚待執行的回中，避免診斷序列被插入干擾；此兩項診斷工具本身的脉寬序列維持原樣，且序列結束後皆會自動回中（校准最後一個脉寬仍完整停留 1.5 秒供量測）。
- 「強制 90°」按鈕（`forceServoC90()`，函式名為歷史名稱）：移到 `SERVO_C_FORCE_ANGLE`（目前 60°，沿用同一套角度→脉寬換算）後固定在該角度，不自動復原；會取消尚待執行的自動回中，並中斷進行中的自我測試／脉寬校准序列。
- 角度與脉寬一律 `constrain` 到設定範圍（角度 0~`SERVO_C_RIGHT_ANGLE`，目前 0~110；脉寬 500~2500us）。
- Web 路由：`/servo-c-left`、`/servo-c-right`、`/servo-c-90`、`/servo-c-test`、`/servo-c-cal`，頁面新增「左移」「右移」「強制 90°」「左右測試」「脉寬校准」按鈕。
- 自我測試（`servoCTest()` / `updateServoC()`）：依序 90° → 左 → 右 → `SERVO_C_FORCE_ANGLE`，每步停留 1500 ms 後自動結束。首步 90° 保留為既有診斷探測點；末步改為回中角度，使這項含左右移動的序列結束時同樣停在 `SERVO_C_FORCE_ANGLE`。由 `updateController()` 每圈呼叫 `updateServoC()` 推進（非阻塞）。手動「左/右」或校准指令會取消進行中的序列。
  - 判讀方式：中位 90° 會動但左右不動 → 端點脉寬超出機構行程，需調整 `SERVO_C_LEFT_PULSE_US`/`SERVO_C_RIGHT_PULSE_US`；完全不動 → 訊號（GPIO13）或供電問題。
- 脉寬校准（`servoCCalibration()` / `updateServoC()`）：依序輸出 `SERVO_C_CAL_PULSES_US`（600/900/1200/1500/1800/2100/2400us），每步停留 1500 ms，最後一段完整停留後自動結束並回到 `SERVO_C_FORCE_ANGLE`；用肉眼量出實際行程後回填 `SERVO_C_LEFT_PULSE_US` / `SERVO_C_RIGHT_PULSE_US`。
- 所有伺服 C 的 Serial 訊息現在都同時印出角度與實際脉寬（µs），可直接判讀韌體輸出。
- `initServoC()` 成功時印 `Servo C initialized (pin=13, attach=500..2500us, left=600us, right=2400us, start angle=0, pulse=600us)`；attach 失敗時印 `[Servo C] attach FAILED (pin=13)`，之後所有寫入都不會輸出 PWM。
- PS4 使用十字鍵 D-pad 左/右（`myController->dpad() & DPAD_LEFT` / `DPAD_RIGHT`，邊緣觸發），呼叫 `servoMoveLeft(2)` / `servoMoveRight(2)`。
- 來源碼：`servoCSource`（0=NONE, 1=WEB, 2=PS4）；狀態查詢 `getServoCSource()`、`getServoCAngle()`；序列查詢 `isServoCTesting()`、`isServoCCalibrating()`。
- 與車輪馬達無關：不寫 DC 馬達/elevator 輸出，也不改變控制權仲裁。

### 7.6 堆塔／送上去序列（stack）

- `stack.h` / `stack.cpp`：獨立的非阻塞狀態機，**不**在 HTTP handler 使用 `delay()`，避免阻塞 PS4／Web／Wi-Fi 與其他伺服序列。
- 兩種模式共用同一狀態機，只有結尾不同：
  - `STACK_MODE_FULL`（堆塔，橘色按鈕 `/stack`）：完整五步驟。`stackStart(1)` 的預設模式，既有呼叫不需改變。
  - `STACK_MODE_UP_ONLY`（送上去，青色按鈕 `/send-up`）：只做前兩步驟，電梯上升結束即 `elevatorStop()` 並回到 IDLE，**不**執行伺服 C 右移／左移與電梯下降。
  - 任一模式進行中再按任一按鈕，都會先釋放前一次序列持有的電梯，再依新模式從頭開始；未知模式值一律當作完整堆塔。
- 順序（每一步完成才進入下一步）：
  1. `triggerServoA(source)`伺服 A 旋轉一次（0° → 130° → 0°，與既有「旋轉 A」完全相同），以 `isServoABusy()` 等待真正結束，另有 `STACK_SERVO_A_TIMEOUT_MS` 安全上限避免卡死。
  2. `elevatorWebHoldUp()` 電梯上升 `STACK_ELEVATOR_UP_MS`（＝`ELEVATOR_RUN_TIME_MS`，預設 2000ms），到時 `elevatorStop()`；此步驟為兩模式的分流判定點（UP_ONLY 至此結束，FULL 續行步驟 3）。
  3.（僅堆塔）`servoMoveRight(source)` 伺服 C 右移（與既有「右移」完全相同），停留 `STACK_SERVO_C_HOLD_MS`（預設 800ms）讓機構到位。
  4.（僅堆塔）`elevatorWebHoldDown()` 電梯下降 `STACK_ELEVATOR_DOWN_MS`（＝`ELEVATOR_RUN_TIME_MS`，預設 2000ms），到時 `elevatorStop()`。
  5.（僅堆塔）`servoMoveLeft(source)` 伺服 C 左移（與既有「左移」完全相同），停留 `STACK_SERVO_C_HOLD_MS`（預設 800ms）後回到 IDLE。此步驟不驅動電梯，故不影響電梯來源仲裁。
- 電梯使用既有 Web 來源 API（來源碼 1），因此 PS4 右搖桿的接管／死區仲裁語意不變。若序列進行中電梯來源被外部改變（PS4 接管或手動停止），序列會中止且**不再干涉**已經由外部控制的電梯。
- `updateStack()` 由 `updateController()` 每圈呼叫（放在 `updateServo()` / `updateServoC()` 之後）；計時一律用 `(long)(millis() - at)` 寫法，可跨越 `millis()` 溢位。
- 不改變車輪、門、伺服 A/C 既有的控制語義；序列只在自己的狀態機內呼叫既有 API。「送上去」與「堆塔」的升降時間皆沿用 `ELEVATOR_RUN_TIME_MS`（即塔頂↔地板全程時間），不另增參數；序列本身不更新虚拟位置，但其升降動作對應塔頂／地板。所有時間為**未硬體驗證**的預設值，請依實機調整 `config.h`。

### 7.3 驅動器注意

- DRV8833 的 VM/VCC/STBY/_CURRENT_LIMIT 與供電接法不由本 README 提供；請依硬體圖與晶片手冊。
- 停止 0 為 coast，不是 brake。
- 不建議同時以 100% duty 長時間卡死/阻擋馬達。

---

## 8. 目前已完成的功能

- [x] ESP32 Wi-Fi STA 連線，失敗每 10 秒自動重連。
- [x] 序列埠輸出 IP 位址（115200 baud）。
- [x] Port 80 HTTP WebServer，伺服器端渲染 HTML。
- [x] Web 輸入 0~255 定速，啟用後預設前進全速該 PWM。
- [x] Web 方向按鈕：前進、後退、左轉、右轉、停止。
- [x] Web「停止」停止馬達，不取消定速設定。
- [x] Web「取消定速」清除定速並停止馬達。
- [x] Web 定速時，方向指令使用固定 PWM 幅度。
- [x] PS4 Bluetooth 連線/斷線事件處理（Bluepad32）。
- [x] PS4 左搖桿差速/混合控制。
- [x] Dead zone 35。
- [x] WEB 模式 PS4 接管閾值 45。
- [x] 定速啟用時 PS4 僅改變方向、速度固定。
- [x] 非定速時 PS4 比例油門，max normalize 至 512 → PWM 255。
- [x] PS4 放開搖桿：有定速則恢復網頁最後輸出，否則停止並回到 NONE。
- [x] Controller 斷線時恢復定速或停止。
- [x] controlMode 顯示於網頁。
- [x] 編譯通過（`esp32-bluepad32:esp32:esp32`，EXIT_CODE=0）。
- [x] ADC/PWM 8-bit (`analogWriteResolution(8)`)。
- [x] 伺服馬達 A 旋轉序列（Web `/servo-a` + PS4 Cross）：0° → 130° → 0°，每段 500ms，結束停在 0°。
- [x] 伺服馬達 A 強制 90°（Web `/servo-a-90`）：移到 90° 後固定，與旋轉序列互相中斷。
- [x] 電梯手動升降：Web「上升／下降」按住持續升降、放開即停；PS4 右搖桿手動升降、回死區停（未硬體驗證）。
- [x] 電梯虛擬位置（初始塔頂，假設速度穩定）與「塔頂／地板」HTTP API 自動定位（`/elev-top`／`/elev-floor`，網頁已無按鈕）：抵達即停；手動升降重置虛擬位置為塔頂（未硬體驗證）。
- [x] 伺服馬達 C 左右移動：Web `/servo-c-left` `/servo-c-right` 與頁面「左移/右移」按鈕；PS4 D-pad 左/右邊緣觸發；移到端點後自動回到 `SERVO_C_FORCE_ANGLE`（未硬體驗證）。
- [x] 伺服馬達 C 強制中間（Web `/servo-c-90`）：移到 `SERVO_C_FORCE_ANGLE` 後固定，中斷進行中的自我測試／校准序列並取消待執行的自動回中（未硬體驗證）。
- [x] 伺服馬達 C 自我測試：Web `/servo-c-test` 與頁面「左右測試」按鈕，序列埠逐步印出角度與脉寬（µs），用於區分角度/訊號/供電故障。
- [x] 伺服馬達 C 脉寬校准：Web `/servo-c-cal` 與頁面「脉寬校准」按鈕，逐段輸出 600~2400us，用於找出實際端點。
---
## 9. 目前尚未完成的功能

- [ ] 電梯手動升降的實機驗證（按住升降、放開停止、Web/PS4 接管、GPIO25/26 輸出）（未硬體驗證）。
- [ ] 電梯虛擬位置與「塔頂／地板」自動定位的實機驗證（調整 `ELEVATOR_RUN_TIME_MS` 使時間位置與機構一致）（未硬體驗證）。
- [ ] 伺服馬達 A 實機驗證（pin、角度、PWM 資源冲突）。
- [ ] 伺服馬達 C（左右移動）實機驗證（pin 13、脉寬端點 600/2400us、與 A/B 的 PWM 資源）；需完成校准使左↔右實際行程達 180°。
- [ ] 馬達編碼器/RPM 量測。
- [ ] 閉迴路 PID 定速（目前僅 PWM）。
- [ ] 持久化設定（重新開機後 fixed speed 不保存）。
- [ ] Web 即時更新（WebSocket/AJAX）。
- [ ] Web 授權/安全。
- [ ] OTA 更新。
- [ ] 多手把同時連線管理（目前只支援單一 `myController`）。
- [ ] PS4 按鈕/扳機功能擴充（目前使用 axisX/axisY + Cross 鈕觸發伺服 A）。
- [ ] 自動化單元/整合測試。
- [ ] Blockage/fault 保護。
- [ ] 轉向/死區/比例可由 Web 調整。

---

## 10. 重要控制函式及參數

### 10.1 `config.h`

```cpp
#define WIFI_SSID     "vivo X90"
#define WIFI_PASSWORD "248163264128256"

constexpr int MOTOR_LEFT_IN1 = 5;
constexpr int MOTOR_LEFT_IN2 = 18;
constexpr int MOTOR_RIGHT_IN1 = 19;
constexpr int MOTOR_RIGHT_IN2 = 21;

constexpr int JOYSTICK_DEAD_ZONE = 35;
constexpr int TAKEOVER_THRESHOLD = 45;
constexpr int MOTOR_PWM_MAX = 255;
constexpr unsigned int MOTOR_PWM_FREQUENCY_HZ = 20000;

constexpr int ELEVATOR_IN1 = 25;
constexpr int ELEVATOR_IN2 = 26;
constexpr int ELEVATOR_SPEED = 220;
constexpr int ELEVATOR_HOLD_SPEED = 250;   // 「電梯維持」慢速上升 PWM（未驗證）
constexpr unsigned long ELEVATOR_RUN_TIME_MS = 2000;  // 虛擬位置：地板↔塔頂全程時間（未驗證）
constexpr unsigned long STACK_ELEVATOR_UP_MS = ELEVATOR_RUN_TIME_MS;    // 堆塔／送上去上升
constexpr unsigned long STACK_ELEVATOR_DOWN_MS = ELEVATOR_RUN_TIME_MS;  // 堆塔下降

constexpr int SERVO_A_PIN = 32;
constexpr int SERVO_A_HOME_ANGLE = 0;
constexpr int SERVO_A_ROTATE_ANGLE = 130;
constexpr int SERVO_A_FORCE_ANGLE = 90;
constexpr unsigned long SERVO_A_HOLD_TIME_MS = 500;

constexpr int SERVO_B_PIN = 33;
constexpr int SERVO_B_HOME_ANGLE = 0;
constexpr int SERVO_B_OPEN_ANGLE = 120;

constexpr int SERVO_C_PIN = 13;
constexpr int SERVO_C_ATTACH_MIN_PULSE_US = 500;
constexpr int SERVO_C_ATTACH_MAX_PULSE_US = 2500;
constexpr int SERVO_C_LEFT_PULSE_US = 600;
constexpr int SERVO_C_RIGHT_PULSE_US = 2400;
constexpr int SERVO_C_LEFT_ANGLE = 0;
constexpr int SERVO_C_RIGHT_ANGLE = 110;
constexpr int SERVO_C_FORCE_ANGLE = 60;
constexpr unsigned long SERVO_C_RETURN_HOLD_MS = 800;   // 左右移動後自動回中的端點停留時間
constexpr int SERVO_C_CAL_PULSES_US[] = {600, 900, 1200, 1500, 1800, 2100, 2400};
constexpr unsigned long SERVO_C_CAL_STEP_MS = 1500;

```

### 10.2 `motor.h`

```cpp
void initMotors();
void setMotor(int pin1, int pin2, int speed);
void setMotors(int left, int right);
void stopMotors();
```

### 10.3 `controller.h`

```cpp
enum ControlMode { NONE, BLUETOOTH, WEB };

void initController();
void updateController();

void webCommand(int left, int right);
void setFixedSpeed(int speed);
void cancelFixedSpeed();

bool isFixedSpeedEnabled();
int getFixedSpeed();
ControlMode getControlMode();
const char* getControlModeName();
```

### 10.4 controller 模組內部狀態

| 狀態 | 型別/預設 | 說明 |
|------|-----------|------|
| `controlMode` | `ControlMode NONE` | 目前控制來源 |
| `fixedSpeedEnabled` | `bool false` | 定速啟用 |
| `fixedSpeed` | `int 0` | 定速 PWM 0~255 |
| `webLeft` / `webRight` | `int 0` | 網頁最後馬達輸出（PS4 回中/斷線恢復用） |
| `webBaseX` / `webBaseY` | `int 0` | WEB 模式下 PS4 接管基準 |
| `myController` | `ControllerPtr nullptr` | 單一手把指標 |

### 10.5 web 內部狀態

- `static WebServer server(80);`

### 10.6 servo_c 模組 API

```cpp
void initServoC();
void servoMoveLeft(int source = 0);   // 1 = Web, 2 = PS4；端點停留後自動回中
void servoMoveRight(int source = 0);  // 同上
void forceServoC90(int source = 0);   // 固定在 SERVO_C_FORCE_ANGLE；取消待執行的回中
void servoCTest(int source = 0);      // 自我測試：90 → 左 → 右 → FORCE_ANGLE，每步 1500ms
void servoCCalibration(int source = 0); // 脉寬校准：600~2400us 逐段輸出，每步 1500ms，結束後自動回中
bool isServoCTesting();               // 自我測試是否執行中
bool isServoCCalibrating();           // 脉寬校准是否執行中
void updateServoC();                  // 由 updateController() 每圈呼叫，推進序列與自動回中
int getServoCSource();                // 0=NONE, 1=WEB, 2=PS4
int getServoCAngle();                 // 目前角度，開機預設為左側角度
```

`servoMoveLeft/Right()` 只「武裝」回中計時，實際回到 `SERVO_C_FORCE_ANGLE` 由 `updateServoC()` 在 `SERVO_C_RETURN_HOLD_MS` 後執行（非阻塞）。若期間呼叫 `forceServoC90()`／`servoCTest()`／`servoCCalibration()`，回中即被取消。

### 10.7 elevator 模組 API（手動升降 + 虛擬位置自動定位）

```cpp
void initElevator();
void elevatorSetUp(int speed);        // PS4 右搖桿上升（PWM = speed），重置虛擬位置為塔頂
void elevatorSetDown(int speed);      // PS4 右搖桿下降，重置虛擬位置為塔頂
void elevatorWebHoldUp();             // Web「上升」按住（PWM = ELEVATOR_SPEED）
void elevatorWebHoldDown();           // Web「下降」按住（同時解除「電梯維持」）
void elevatorWebHoldLatch();          // Web「電梯維持」：慢速上升閂鎖（ELEVATOR_HOLD_SPEED）
void elevatorMoveToTop();             // Web「塔頂」：自動上升直到虛擬位置到塔頂後停止
void elevatorMoveToFloor();           // Web「地板」：自動下降直到虛擬位置到地板後停止
void elevatorResetVirtualPositionToTop(); // 手動升降時取消自動定位並重置虛擬位置為塔頂
void elevatorStop();                  // 立即停止（解除閂鎖與自動定位；自動定位中停止保留推估值）
void updateElevator();                // 非阻塞推進自動定位，由 updateController() 每圈呼叫
int  getElevatorSource();             // 0=NONE, 1=WEB, 2=PS4
unsigned long getElevatorVirtualPositionMs(); // 0=地板, ELEVATOR_RUN_TIME_MS=塔頂
```

### 10.8 servo 模組 API（伺服 A）

```cpp
void initServo();
void triggerServoA(int source = 0);   // 旋轉序列 0° → 130° → 0°，每段 500ms，結束停在 0°
void forceServoA90(int source = 0);   // 強制移到 90° 並固定，直到下一次指令
void updateServo();                   // 由 updateController() 每圈呼叫，推進旋轉序列
int  getServoSource();                // 0=NONE, 1=WEB, 2=PS4
bool isServoABusy();                  // 旋轉序列進行中才為 true
```

### 10.9 stack 模組 API（堆塔／送上去序列）

```cpp
enum StackMode { STACK_MODE_FULL, STACK_MODE_UP_ONLY };
void stackStart(int source = 0, StackMode mode = STACK_MODE_FULL);
    // 1 = Web；啟動/重新啟動非阻塞序列
    // FULL = 堆塔（五步驟，預設）；UP_ONLY = 送上去（兩步驟）
void updateStack();                   // 由 updateController() 每圈呼叫，推進序列
```

---
## 11. 已知問題及注意事項

- 「定速」為固定 PWM，不是 RPM 定速；要維持實際轉速需要編碼器與 PID。
- 電梯手動升降為直接控制，沒有位置回饋與軟限位：按住不放會持續運轉到底（可能頂到機構），需由操作者放開或按「停止」；無過電流/堵轉保護。
- 虛擬位置以時間推算（`ELEVATOR_RUN_TIME_MS`），不是實體回饋：速度不穩、堵轉或中途停止都可能造成與機構位置偏差；每次手動升降都以「已回到塔頂」假設重置。堆塔／送上去序列不更新虛擬位置。
- 停止為 coast，不是 brake。
- Web 使用 GET route，重新整理會重送指令。
- Web 無認證，同網段可控制。
- 頁面非即時更新，需 reload。
- `PS4Bluepad32` 雖安裝，原始碼未使用；`ESP32Servo` 已在 servo.cpp 使用。
- `JOYSTICK_DEAD_ZONE=35`，`TAKEOVER_THRESHOLD=45` 為硬編譯常數，需重新編譯調整。
- `setFixedSpeed()` 會 `recordWebBaseline()`、設定 `webLeft = webRight = fixedSpeed`，並 `updateControl(WEB, ...)`；呼叫時就把控制權切到 WEB 並使馬達前進 fixedSpeed。
- PS4 回中邏輯在任何定速狀態下皆停止馬達，不再恢復 `webLeft/webRight`。
- 無多手把管理；若多 PS4 連線，只保留最後 `myController`。
- Web 輸入若非完整非負整數，route 忽略並仍回頁，不做錯誤提示。
- `connectWiFi()` 在 `setup`；`WiFi.reconnect()` 在 `loop`（每 10 秒），無逾時/連線失敗中止。
- 主迴圈已改為自由運轉（無固定 `delay`）；Wi-Fi 狀態檢查每 1 秒一次。
- `MOTOR_PWM_FREQUENCY_HZ` 會改變 DC 馬達 PWM 頻率（硬體相關參數）；若實機運轉異常，設 0 還原預設。

---

## 12. 編譯及燒錄方式

### 12.1 Arduino IDE 手動步驟

1. 將整個資料夾放在 Arduino sketchbook。
2. 用 Arduino IDE 2.x 開啟 `ESP32_DualMotor_Controller.ino`。
3. Board Manager 安裝 `esp32_bluepad32` (esp32-bluepad32) 4.1.0。
4. 選擇開發板：ESP32 Dev Module（或實際模組）。
5. 確認函式庫：
   - Bluepad32_ESP32 3.7.0（core 內建）
   - 不需要 PS4Bluepad32 / ESP32Servo（目前程式未使用）
6. 修改 `config.h` 的 `WIFI_SSID` / `WIFI_PASSWORD`。
7. 點選驗證 (Verify)。
8. 選擇 serial port，點選上傳 (Upload)。
9. 開啟 Serial Monitor（115200 baud）取得 IP。

你發現了一個很重要的問題。這段 README 寫法確實可能讓 Cline 誤判目前的開發環境。

問題在於：README 記錄了 Arduino CLI 的編譯指令，但沒有記錄 Arduino CLI 在這台 Windows 電腦上的實際安裝路徑。

所以新聊天室的 Cline 看到：

powershell

```powershell
arduino-cli compile ...
```

就直接執行，結果 Windows 找不到 `arduino-cli`，接著它就開始搜尋整個 C 槽。

### 12.2 Arduino CLI 環境設定（Windows）

本專案使用 Arduino IDE 內附的 Arduino CLI。

目前已確認的 Arduino CLI 實際路徑：

powershell

```powershell
C:/Users/DEMO_223828/AppData/Local/Programs/Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe
```

**重要注意事項：**

- 目前 Windows 環境尚未將 Arduino CLI 加入 PATH。
- 不可直接假設 `arduino-cli` 指令可以在 PowerShell 執行。
- 執行編譯時，必須使用上述完整路徑。
- 不可為了尋找 Arduino CLI 而遞迴搜尋整個 C 槽。
- 如果上述路徑不存在，應先向使用者回報，不要自行安裝或修改環境。

### 12.3 編譯指令

請在專案根目錄執行：

powershell

```powershell
$cli = "C:/Users/DEMO_223828/AppData/Local/Programs/Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe"

& $cli compile --fqbn esp32-bluepad32:esp32:esp32 --output-dir build .
```

編譯限制：

1. 一次只執行一個編譯程序。
2. 最多等待 120 秒。
3. 編譯逾時時，先檢查原程序狀態，不可重複啟動。
4. 編譯失敗時，先回報實際錯誤訊息。
5. 不可為了通過編譯而任意修改無關程式。
6. 不可無限重試。

### 12.4 已驗證編譯結果（原始基線）

- 狀態：成功 `EXIT_CODE=0`（歷史紀錄）
- FQBN：`esp32-bluepad32:esp32:esp32`
- Flash（程式）：1,158,209 / 1,310,720 bytes（約 88%）
- RAM（全域）：106,180 / 327,680 bytes（約 32%）

注意：以上是原始專案的歷史編譯基線，不代表目前修改後的程式已經成功編譯。


### 12.6 最佳化後編譯結果（本次效能 / 穩定性 pass）

- 狀態：成功，`EXIT_CODE=0`
- FQBN：`esp32-bluepad32:esp32:esp32`
- Flash（程式）：1,168,369 / 1,310,720 bytes（約 89%）
- RAM（全域）：106,644 / 327,680 bytes（約 32%）
- 重點：PS4/Web/馬達/elevator 核心功能不變；僅減少不必要 I/O 與字串重建。
- 未做實機燒錄、Wi-Fi / PS4 / 馬達 / 電梯測試。

### 12.5 常見問題

- `Bluepad32.h` 找不到：誤選 `esp32:esp32` board package；請選 `esp32-bluepad32:esp32`。
- PS4 無法連線：確認 handhold pairing 與 Bluepad32 行為；本 README 不推測 pairing 硬體流程。
- Web 無法連線：確認 same subnet、IP、Wi-Fi 憑證。
- 編譯後請移除暫存 `build/`、`compile_out.txt`、`compile_err.txt`（本 README 基線測試產生）。

---

## 13. 開發交接紀錄

> 每次新增/修改功能後，必須在此區塊新增一筆紀錄，至少包含：本次完成的功能、修改的檔案、新增或修改的 GPIO、新增的控制參數、編譯及測試結果、尚未完成的事項。

### 13.1 2026-08-11 — README 建立 / 專案基線

- 本次完成的功能：
  - 建立本 README 基線；整理硬體/環境、Web 通訊、PS4 控制、GPIO、馬達、函式/參數、狀態清單。
- 修改的檔案：
  - `README.md`（僅本次文件更新）
- 新增或修改的 GPIO：
  - 無（本次僅文件）。
- 新增的控制參數：
  - 無（本次僅文件）。
- 編譯及測試結果：
  - FQBN `esp32-bluepad32:esp32:esp32` 驗證編譯成功，`EXIT_CODE=0`。
  - Flash 1,158,209 / 1,310,720 bytes（~88%）；RAM 106,180 / 327,680 bytes（~32%）。
  - 未做實機燒錄、Wi-Fi/PS4/馬達測試。
- 尚未完成的事項：
  - 伺服、編碼器/PID、Web 即時更新/安全、OTA、多手把、自動化測試等（見第 9 節）。

### 13.2 未來更新模板

- 本次完成的功能：
- 修改的檔案：
- 新增或修改的 GPIO：
- 新增的控制參數：
- 編譯及測試結果：
- 尚未完成的事項：

### 13.3 2026-08-11 — 電梯功能（Elevator）新增

- 本次完成的功能：
  - 新增電梯上升/下降/停止 Web 路由與按鈕。
  - Web 上升/下降：直流馬達正/反轉後固定時間自動停止（millis 非阻塞）。
  - Web 停止：立即停止電梯馬達，優先權最高。
  - PS4 右側搖桿控制電梯上升/下降，回死區停止。
  - 手把斷線時停止 PS4 控制的電梯。
  - 方向切換先停止再切換。
  - 使用 ownership 避免 Web 與 PS4 指令互相覆蓋。
- 修改的檔案：
  - `.ino`、`config.h`、`controller.cpp`、`controller.h`（未修改）、`elevator.h`、`elevator.cpp`、`web.cpp`
- 新增或修改的 GPIO：
  - `ELEVATOR_IN1 = 25`、`ELEVATOR_IN2 = 26`（**未驗證，請依實際接線調整**）。
- 新增的控制參數：
  - `ELEVATOR_SPEED = 255`、`ELEVATOR_RUN_TIME_MS = 2000`（**未驗證**）。
  - 右搖桿 API：`axisRY()`。
- 編譯及測試結果：
  - FQBN `esp32-bluepad32:esp32:esp32` 編譯成功（未做實機測試）。
- 尚未完成的事項：
  - 電梯馬達實際接線、PWM、運轉時間需實機驗證。
  - 右搖桿方向可能需依實際軸向調整正負號。

---

### 13.4 2026-11-08 — 伺服馬達 A 基礎功能新增

- 需求：新增 Web + 手把藍色按鍵，令伺服馬達 A 旋轉固定角度後自動恢復，不影響既有 DC 馬達/elevator 行為。
- 實作方式：
  - 新增 `servo.h` / `servo.cpp`，使用 `ESP32Servo`，採 non-blocking 定時恢復。
  - Web 新增 `/servo-a` 與「旋轉 A」按鈕。
  - PS4 使用 Cross (X) 鈕作為功能鍵（`myController->a()`，邊緣觸發），呼叫 `triggerServoA(2)`。
  - `updateServo()` 在 `updateController()` 中執行，故無手把時亦可恢復。
- Web 觸發呼叫 `triggerServoA(1)`。
- 來源碼：`servoSource`（0=NONE, 1=WEB, 2=PS4）。
- 新增或修改的 GPIO：
  - `SERVO_A_PIN = 32`（**未驗證**）。
- 新增控制參數：
  - `SERVO_A_HOME_ANGLE = 0`、`SERVO_A_ROTATE_ANGLE = 90`、`SERVO_A_HOLD_TIME_MS = 500`（**未驗證**）。
- 編譯及測試結果：
  - FQBN `esp32-bluepad32:esp32:esp32` 編譯成功（未做實機測試）。
- 尚未完成的事項：
  - 伺服腳位、角度、復原時間需實機驗證。
  - 是否改用手把 R1/Square 等按鍵待使用者決定。

### 13.5 2026-11-08 — 門（Servo B）功能新增

- 需求：新增 Web + 手把按鍵，令伺服馬達 B 旋轉一定角度實現「開門」，另一功能鍵旋轉回原位實現「關門」。
- 實作方式：
  - 新增 `door.h` / `door.cpp`，使用 `ESP32Servo` 控制 servo B。
  - Web 新增 `/door-open`、`/door-close` 與「開門」「關門」按鈕。
  - PS4 使用 Square (`x`) 或 R1 開門、Circle (`b`) 或 L1 關門（邊緣觸發），呼叫 `doorOpen(2)` / `doorClose(2)`。
- 來源碼：`doorSource`（0=NONE, 1=WEB, 2=PS4）、`isDoorOpen()`。
- 新增或修改的 GPIO：
  - `SERVO_B_PIN = 33`（**未驗證**）。
- 新增控制參數：
  - `SERVO_B_HOME_ANGLE = 0`、`SERVO_B_OPEN_ANGLE = 120`（**未驗證**）。
- 編譯結果：
  - FQBN `esp32-bluepad32:esp32:esp32` 編譯成功（未做實機測試）。
- 尚未完成的事項：
  - servo B 腳位、角度需實機驗證。

### 13.6 2026-11-08 — 電梯三層 Web 目標控制改版

- 需求：Web 電梯改為三層目標控制（塔頂 / 梯子 / 地板），保留 PS4 右搖桿手動上升/下降。
- 實作方式：
  - 新增 `ELEVATOR_LADDER_TIME_MS = 1000`（獨立常數，待實測；**非** `RUN_TIME/2`）。
  - 電梯改用虛擬位置 `0..ELEVATOR_RUN_TIME_MS`，Web 目標層移動到對應 ms 後自動停止。
  - 新增 API：`elevatorTopWeb()`、`elevatorLadderWeb()`、`elevatorFloorWeb()`，並保留相容別名與舊 up/down。
  - Web 路由新增 `/elev-top`、`/elev-ladder`、`/elev-floor`、`/elev-stop`；舊 `/elev-up`、`/elev-down` 仍可用。
  - PS4 右搖桿仍使用 `elevatorSetUp()` / `elevatorSetDown()`，軟限位維持。
- 修改的檔案：
  - `config.h`、`elevator.h`、`elevator.cpp`、`web.cpp`、`README.md`
- 新增/修改的控制參數：
  - `ELEVATOR_LADDER_TIME_MS`（**未驗證**）
- 編譯及測試結果：
  - 本環境無 Arduino toolchain；已以 `g++ -std=c++17 -fsyntax-only` 檢查 `elevator.cpp` 語法通過。
  - 尚未實機燒錄與測試。
- 尚未完成的事項：
  - Arduino/ESP32 toolchain 完整編譯、燒錄、實機驗證三層時間與 PS4 行為。

### 13.7 2026-11-09 — 效能與穩定性最佳化 pass（功能不變）

- 本次完成的功能：
  - 馬達輸出：`setMotor()` 增加相同命令快取，避免不必要重複 `analogWrite`，降低 I/O 與抖動。
  - Web HTML：`getHTML()` 增加快取（key = control mode / fixed speed / fixed-speed 狀態），避免每次請求重建整頁字串。
  - 電梯計時：`beginMoveToPosition()` 將 `millis()` 取值合併為單一時間基準，減少重複取時與微小誤差。
  - Wi-Fi：`connectWiFi()` 啟用 `WiFi.setAutoReconnect(true)` 提升斷線恢復穩定性。
  - 內部 helpers：`applyDeadZone()` / `updateControl()` 標記 `inline`（僅編譯期最佳化，不改變行為）。
- 修改的檔案：
  - `motor.cpp`、`controller.cpp`、`elevator.cpp`、`web.cpp`、`ESP32_DualMotor_Controller.ino`、`README.md`
- 新增或修改的 GPIO：
  - 無。
- 新增的控制參數：
  - 無。
- 編譯及測試結果：
  - FQBN `esp32-bluepad32:esp32:esp32` 編譯成功，`EXIT_CODE=0`。
  - Flash 1,168,369 / 1,310,720 bytes（約 89%）。
  - RAM 106,644 / 327,680 bytes（約 32%）。
  - 未做實機燒錄、Wi-Fi / PS4 / 馬達 / 電梯測試。
- 安全性說明：
  - 未改變任何控制語義、限位、停止條件與所有權仲裁；僅減少重複輸出與重建。
- 未來修改提醒（cache / 計時變更相關）：
  - `getHTML()` 只快取 control mode / fixed speed / 定速狀態；若 HTML 新增任一動態內容（IP、電梯位置、感測值、伺服狀態等），必須同步擴充 cache key，否則會送出過期頁面。
  - `motorCaches[8]` 目前可容 8 組 distinct pin pairs；若新增馬達軸/通道且超過此數量，快取會退化為不快取（功能仍正常），但應同步評估容量。
  - 其他模組不可直接 `analogWrite` setMotor 已管理的腳位；如需變更 PWM，應透過 `setMotor()`，避免快取狀態與硬體不一致。
  - `WiFi.setAutoReconnect(true)` 是斷線恢復策略；若未來需要精確偵測連線狀態，不可假設「未斷線」。
  - 電梯計時已合併單一 `millis()` 基準；修改移動時間/速度 calculations 時勿恢復為多次取時，以免微小誤差。
- 尚未完成的事項：
  - 實機驗證最佳化是否改善實際響應與穩定性；必要時以 Serial/profiler 量測 loop 時間。

### 13.8 2026-11-12 — 反應速率／精度／穩定性最佳化 pass

- 本次完成的功能：
  - 主迴圈移除 `delay(10)`，改為自由運轉：PS4／網頁／電梯事件處理延遲由 ~10ms 降至 1ms 以內；Wi-Fi 狀態檢查改為每 1 秒一次，減少每圈固定開銷。
  - Wi-Fi：`connectWiFi()` 新增 `WiFi.setSleep(false)`（降低網頁控制延遲抖動）與 `WiFi.persistent(false)`（不寫 NVS，減少 flash 磨損）。（`setSleep(false)` 已於 13.12 改回 `true`，見該節）
  - 搖桿死區線性重映射（`applyDeadZoneRemap`）：|value| ∈ [35, 511] → [0, 511]，消除越過死區時的速度突跳（原本直接跳到約 35 PWM），小幅操作低速解析度更細；PS4 左搖桿（車輪）與右搖桿（電梯速度）皆適用。
  - WEB 接管判定改用原始軸值與 `webBaseX/webBaseY` 比較（`TAKEOVER_THRESHOLD=45` 語意不變：自網頁指令時的停駐位置位移達 45 即接管），避免重映射後接管閾值失真。
  - 電梯 PS4 虛擬位置積分改為殘差累積（`elevManualAcc`）：高頻迴圈下 `elapsed` 常為 0，原作法每輪直接整除會把低速位移截斷成 0（位置停滯、軟限位失準）；並將 `elevatorSetUp/Down` 改為僅在方向/來源切換時重置積分基準，持續同向運轉時連續積分。
  - 電梯初始化改用共用的 `initDcMotorPins()`（motor 模組），與車輪馬達一致。
  - DC 馬達 PWM 頻率統一設為 20kHz（`MOTOR_PWM_FREQUENCY_HZ = 20000`，全域 `analogWriteFrequency()`）：消除低速可聞嘯叫、小 PWM 輸出較平順；設 0 可還原 core 預設（約 1kHz）。此為本次唯一影響硬體行為的參數變更，未實機驗證。
  - 開機穩定性：馬達/電梯 PWM 腳位初始化時先 `analogWrite(pin, 0)` 輸出 0%（附加 LEDC 通道），避免開機瞬間抖動。
- 修改的檔案：
  - `config.h`、`motor.h`、`motor.cpp`、`controller.cpp`、`elevator.cpp`、`ESP32_DualMotor_Controller.ino`、`README.md`
- 新增或修改的 GPIO：
  - 無（腳位配置不變）。
- 新增的控制參數：
  - `MOTOR_PWM_FREQUENCY_HZ = 20000`（DC 馬達 PWM 頻率 Hz；0 = core 預設約 1kHz）。
- 編譯及測試結果：
  - FQBN `esp32-bluepad32:esp32:esp32` 編譯成功，`EXIT_CODE=0`。
  - Flash 1,168,689 / 1,310,720 bytes（約 89%）；RAM 106,716 / 327,680 bytes（約 32%）。
  - 編譯暫存 `build/` 已清除。
  - 未做實機燒錄、Wi-Fi / PS4 / 馬達 / 電梯 / 伺服測試。
- 安全性說明：
  - 控制權仲裁、限位、停止條件（coast）、電梯三層語意皆不變；`TAKEOVER_THRESHOLD` 透過原始軸值比較維持原閾值語意。
  - `analogWriteFrequency()` 為全域設定：會重新設定所有 analogWrite 已配置通道；本專案僅 DC 馬達/電梯使用 analogWrite（LEDC 高位通道），ESP32Servo 使用自有的低位通道，兩者不相干，但**新增任何 analogWrite 腳位都會套用 20kHz**。
- 未來修改提醒：
  - 主迴圈自由運轉後，任何模組不得在 loop 熱路徑加入阻塞呼叫（如長串列輸出、阻塞式 delay）。
  - 電梯 PS4 積分依賴 `updateElevPosition()` 每圈被呼叫；修改 `elevatorSetUp/Down` 時勿恢復為每圈重置 `elevManualStartMs`。
  - 若實機 20kHz PWM 運轉異常，將 `MOTOR_PWM_FREQUENCY_HZ` 設 0 還原。
- 尚未完成的事項：
  - 實機驗證：20kHz PWM、死區重映射操控手感、接管閾值手感、電梯低速積分與軟限位、Wi-Fi 延遲改善。
  - 其餘同第 9 節（編碼器/PID、Web 即時更新、OTA 等）。

### 13.9 2026-11-22 — 電梯兩層位置（低樼 / 高樼）改版

- 需求：原本電梯上升下降有三個位置（地板 / 梯子 / 塔頂），改為只有低樼（地板）與高樼（塔頂）兩個位置。
- 修改：`ELEV_LEVEL_POS_MS` 改為 `[2]`（`0` / `ELEVATOR_RUN_TIME_MS`）；`nearestLevel` 迴圈上限與 `beginMoveToLevel` 的層上限改為 1；`elevatorTopWeb()` 改為移動到高樼；舊版 `elevatorUpWeb()` / `elevatorDownWeb()` 映射到新兩層；`elevatorLadderWeb()` 相容別名改為移動到高樼。
- 移除：`config.h` 中不再使用的 `ELEVATOR_LADDER_TIME_MS`。
- 同步修正（前次漏改）：`web.cpp` 頁面移除與「塔頂」重複的「梯子」按鈕（`/elev-ladder` 路由仍保留為相容）；第 4.3 節路由表與第 7.4 節說明改為兩層語意並標註 `/elev-ladder` 為相容路由。
- 未變動：PS4 觸發、`elevatorStop()`、`updateElevator()` 等其他功能。
- 編譯及測試結果：`arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32` 通過；Flash 1,168,541 / 1,310,720 bytes（約 89%），RAM 106,716 / 327,680 bytes（約 32%）。（含上述同步修正後複驗，`EXIT_CODE=0`）

---

### 13.10 2026-11-27 — 伺服馬達 C「左右移動」功能新增

- 需求：新增「按左移到固定角度、按右移到固定角度」的左右移動控制，Web 與 PS4 皆可操作。
- 實作方式：
  - 新增 `servo_c.h` / `servo_c.cpp`，使用 `ESP32Servo`；**位置式**控制（到角後維持，不自動回中）。
  - Web 新增 `/servo-c-left`、`/servo-c-right` 路由與頁面「左移」「右移」按鈕（`web.cpp`）。
  - PS4 使用十字鍵 D-pad 左/右（`dpad() & DPAD_LEFT` / `DPAD_RIGHT`，邊緣觸發），呼叫 `servoMoveLeft(2)` / `servoMoveRight(2)`（`controller.cpp` 的 `handleServoCPS4()`，於 `updateController()` 中呼叫）。
  - `.ino` 於 `setup()` 增加 `initServoC()`，開機停在左角度。
- 修改的檔案：`config.h`、`servo_c.h`（新）、`servo_c.cpp`（新）、`controller.cpp`、`web.cpp`、`ESP32_DualMotor_Controller.ino`、`README.md`
- 新增或修改的 GPIO：
  - `SERVO_C_PIN = 13`（**未驗證**；未與現有 5/18/19/21/25/26/32/33 衝突）。
- 新增的控制參數：
  - `SERVO_C_LEFT_ANGLE = 0`、`SERVO_C_RIGHT_ANGLE = 180`（**未驗證**）。
- 編譯及測試結果：
  - `arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32` 成功，`EXIT_CODE=0`。
  - Flash 1,169,605 / 1,310,720 bytes（約 89%）；RAM 106,812 / 327,680 bytes（約 32%）。
  - 未做實機燒錄、Wi-Fi / PS4 / 馬達 / 伺服測試。
- 安全性說明：
  - 未變更既有車輪、電梯、伺服 A、門的控制語義與仲裁；伺服 C 僅寫入自己的 `Servo` 物件。
  - 頁面新增內容為靜態按鈕，未新增動態顯示，故 `getHTML()` 快取 key 不需修改。
- 尚未完成的事項：
  - 伺服 C 腳位（13）、角度（0/180）實機驗證；D-pad 方向若與實際機械左右相反，需對調 `SERVO_C_LEFT_ANGLE`/`SERVO_C_RIGHT_ANGLE` 或按鍵映射。
  - ESP32Servo 同時 attach 三顆伺服與 `analogWrite` 20kHz 通道的資源衝突實機確認。

---

### 13.11 2026-11-27 — 伺服馬達 C「有聲音但不轉」除錯 pass（新增自我測試與診斷輸出）

- 症狀：按左/右時序列埠有印 `Servo C moved LEFT/RIGHT`，伺服有聲音但不轉；接線依 `config.h`，外接 5V 且負極已接 ESP32 GND；同板的門（Servo B, GPIO33）正常。
- 靜態檢查結果（未變更既有行為）：
  - 工具鏈為 `esp32-bluepad32:esp32:esp32`（platform 4.1.0 / `ESP_ARDUINO_VERSION` **2.x** LEDC API：`ledcSetup` + `ledcAttachPin`），`ESP32Servo` 3.2.1 會走 2.x 分支，`motor.cpp` 的單參數 `analogWriteResolution(8)` / `analogWriteFrequency(20000)` 在此 core 合法。
  - LEDC 通道分配：`analogWrite` 由高往低分配，6 個 DC 腳位（5/18/19/21 + 電梯 25/26）佔通道 15~10（group 1，timer 3/3/2/2/1/1，20kHz）；`ESP32Servo` 由低分配 → Servo A=通道 0、B=通道 1（group 0 timer 0）、**C=通道 8（group 1 timer 0，50Hz/16-bit）**。
  - 即三者共用資源不衝突、50Hz 設定不同 timer；`LEDC_CHANNELS = 8<<1 = 16`，通道 8 有效。故韌體端 GPIO13 應輸出 50Hz，故障點在訊號線/機構行程/供電能力。
- 修改的檔案：`servo_c.h`、`servo_c.cpp`、`controller.cpp`、`web.cpp`、`README.md`
- 新增內容：
  - `initServoC()` 成功印 `Servo C initialized (pin=..., pulse=...us, start angle=...)`，失敗另印 `[Servo C] attach FAILED`。
  - `servoCTest(source)` / `isServoCTesting()` / `updateServoC()`：非阻塞序列 90° → 左 → 右 → 90°，每步 1500 ms；`updateController()` 每圈呼叫 `updateServoC()`。
  - 手動 `servoMoveLeft/Right` 會取消進行中的自我測試。
  - Web 新增 `/servo-c-test` 路由與頁面「左右測試」按鈕（靜態按鈕，`getHTML()` 快取 key 不變）。
- 判讀對照：
  - 測試中 90° 會動、左右不動且有嗡嗡聲 → 角度超出機構行程，調 `SERVO_C_LEFT_ANGLE`/`SERVO_C_RIGHT_ANGLE`。
  - 全程不動 → 查 GPIO13 訊號線、5V 電源是否在負載下掉壓（量伺服端電壓）、機構是否卡死。
- 編譯及測試結果：
  - `arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32` 成功，`EXIT_CODE=0`。
  - Flash 1,170,489 / 1,310,720 bytes（約 89%）；RAM 106,820 / 327,680 bytes（約 32%）。
  - 未做實機燒錄與伺服實機測試（需實機驗證自我測試序列）。

---

### 13.12 2026-11-27 — 修復開機無限重啟（WiFi+BT 共存 abort）與伺服 C pulse 範圍

- 症狀：燒錄後開機無限重啟。序列埠完整輸出：
  ```
  Servo C initialized (pin=13, pulse=1000..2000us, start angle=30).
  Waiting for PS4 controller...
  E (1766) wifi:Error! Should enable WiFi modem sleep when both WiFi and Bluetooth are enabled!!!!!!
  abort() was called at PC 0x40174118 on core 0
  Backtrace: 0x40083829:0x3ffe66d0 ... （ELF file SHA256: 884ae4f7c4df692e）
  Rebooting...
  ```
- 根因：`connectWiFi()` 的 `WiFi.setSleep(false)`（關閉 modem sleep）。Bluepad32 已啟動 BT，ESP-IDF 規定 WiFi+BT 共存時必須允許 modem sleep，否則 `esp_wifi` 直接 `abort()`。與伺服馬達邏輯無關（崩潰點在 `ppTask` / wifi 路徑）。
- 修正：`WiFi.setSleep(true)`（`ESP32_DualMotor_Controller.ino`），保留 `WiFi.persistent(false)` 與 `WiFi.setAutoReconnect(true)`。代價：Wi-Fi 閒置依 DTIM 省電，網頁延遲略增。
- 同時調整（伺服 C「有聲音但不轉」的軟體面原因）：
  - `config.h` 新增 `SERVO_C_MIN_PULSE_US=1000` / `SERVO_C_MAX_PULSE_US=2000`，`initServoC()` 改用 `attach(pin, min, max)` 明確指定 pulse；不再使用 ESP32Servo 預設 544~2400us（會把舵盤推過機械終點造成堵轉）。
  - `SERVO_C_LEFT_ANGLE` / `SERVO_C_RIGHT_ANGLE` 一度改為 30/150 避開機械終點，後調回 0/180（目前值，**未驗證**，依實機行程調整）。
- 修改的檔案：`ESP32_DualMotor_Controller.ino`、`config.h`、`servo_c.cpp`、`README.md`
- 編譯及測試結果：
  - `arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32 -p COM5 --upload` 成功，`EXIT_CODE=0`，`Hash of data verified`（Flash 1,175,177 bytes 約 89%）。
  - **實機驗證通過**：重設後連續擷取 20 秒，輸出 `System ready.` → `Wi-Fi Connected!` → `ESP32 IP: 10.62.28.17`，無 abort、無重啟循環。
  - 伺服 C 的左右實機動作仍待使用者測試（自我測試序列 / 「左右測試」按鈕）。

---

### 13.13 2026-11-29 — 電梯「完全不動」除錯 pass（新增 Serial 診斷輸出）

- 症狀：按網頁「塔頂/地板」與 PS4 右搖桿，電梯馬達**完全沒反應且無聲**；同一塊板的車輪馬達、門、伺服 A/C 皆正常；測試時 PS4 未連線（故 `handleElevatorPS4()` 提前 return，不干擾 Web 指令）。
- 靜態檢查（未變更任何控制邏輯）：
  - 命令鏈路完整：`/elev-top` → `elevatorTopWeb()` → `beginMoveToPosition(2000)` → `setElevatorMotor(255)` → `setMotor(25,26,255)` → `analogWrite(25,255)/analogWrite(26,0)`；`updateElevator()` 有在 `loop()` → `updateController()` 中被呼叫。
  - 讀取工具鏈 `cores/esp32/esp32-hal-ledc.c`（esp32-bluepad32 4.1.0）確認：`analogWrite` 由高往低分配通道，6 個 DC 腳位（5/18/19/21 + 電梯 25/26）佔通道 15~10，`ledcSetup` 參數為 20kHz/8-bit；**通道未耗盡、與 ESP32Servo 無 timer 衝突**（伺服 C 走 group1 timer0，電梯走 group1 timer1）。
  - 因此「firmware 有輸出但馬達無聲」的嫌疑集中在：電梯驅動板不在 GPIO25/26（`config.h` 標註未驗證）、驅動板未供電/未共地/EN-STBY 未接。
  - 另發現一個**軟體面的假性不動**：`beginMoveToPosition()` 的 `|diff| < 25ms` 到位判定，而**開機時虛擬位置一律重置為 0（地板）**；若電梯實體停在塔頂，按「地板」會直接走「判定已到位」分支，不輸出任何 PWM。
- 修改的檔案：`elevator.cpp`、`controller.cpp`、`README.md`
- 新增 Serial 輸出（**僅在狀態改變時列印**，不破壞主迴圈自由運轉）：
  - `setElevatorMotor()`：輸出值改變時印 `[ELEV] 馬達輸出 PWM=n（GPIO25 / GPIO26）`；PWM=0 必印，其他變化節流 150ms，節流時不更新 `elevLoggedSpeed` 以便下一圈補印。
  - `initElevator()`：印腳位/PWM/`RUN_TIME` 與首筆輸出（開機自檢）。
  - `beginMoveToPosition()`：印 `Web 指令：目標/目前/差`、`啟動 上升|下降 → 目標ms，約 Nms 後自動停止`；以及關鍵的 `差距 Nms < 25ms → 判定已到位，不啟動馬達`。
  - `elevatorSetUp/Down()`：印 `PS4 啟動上升/下降（PWM=n），目前虛擬位置=nms`；撞軟限位時印 `虛擬位置已達塔頂/地板 → 忽略指令`（以 `elevLimitWarnedUp/Down` 去重，只印一次）。
  - `updateElevator()`：印 `抵達目標 Nms，自動停止`、`PS4 撞到軟限位 → 自動停止`。
  - `elevatorStop()`：僅在原狀態非 `ELEV_STOP` 時印 `停止（原狀態、來源、虛擬位置）`。
  - `controller.cpp` `handleElevatorPS4()`：Web 自動運轉被右搖桿 takeover 時印 `[ELEV] PS4 右搖桿接管 → 中止 Web 自動運轉`。
- 新增/修改的 GPIO、控制參數：無（**不改變任何控制語義、限位、停止條件與仲裁**，僅加 log）。
- 編譯及測試結果：
  - `arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32` 成功，`EXIT_CODE=0`。
  - Flash 1,176,425 / 1,310,720 bytes（約 89%）；RAM 106,852 / 327,680 bytes（約 32%）。
  - 未做實機測試（需使用者依序列埠輸出判讀）。
- 判讀方式（下一次實機測試）：
  1. 按「塔頂」**完全沒有任何 `[ELEV]` 輸出** → HTTP 請求未到 handler（網路/頁面問題），與馬達無關。
  2. 有 `[ELEV] Web 指令... 啟動上升` 與 `馬達輸出 PWM=255`，但馬達無聲 → **GPIO25/26 沒有訊號抵達驅動板**：查接線腳位（`config.h` 預設值未驗證）、驅動板供電、ESP32 與驅動板是否共地、EN/STBY。
  3. 出現 `差距 0ms < 25ms → 判定已到位` → 不是故障，是開機虛擬位置（=地板）與實體位置不同步；按另一層或重設後再測。
  4. 出現 `虛擬位置已達塔頂/地板 → 忽略指令` → 軟限位已到，先按反方向。
- 尚未完成的事項：
  - 依上述判讀結果確認是接線/供電問題還是到位判定問題。
  - 電梯實體位置目前**沒有回饋**（無編碼器/限位開關），開機只能假設在地板；若需實體同步，需新增限位開關或「重新校正位置」指令。
  - 其餘同第 9 節。

---

### 13.14 2026-12-02 — 伺服馬達 C「按左/右只轉 90°」除錯（角度與脉寬解耦）

- 症狀：Web/PS4 按「左移」「右移」時，Serial 正確印出 `angle=0` / `angle=180`（與 `config.h` 設定一致），但伺服實際只轉約 90°，不是設計上的 180° 行程差。
- 靜態檢查（確認不是程式邏輯 bug）：
   - 指令鏈完整：`/servo-c-left` → `servoMoveLeft(1)` → `servoCWrite(SERVO_C_LEFT_ANGLE=0)`；`/servo-c-right` → `servoMoveRight(1)` → `servoCWrite(SERVO_C_RIGHT_ANGLE=180)`；`servoCWrite()` 只做 `constrain(0..180)`，沒有砍半。
   - PS4 D-pad 走同一組函式；沒有任何地方重新定義或改寫伺服 C 角度。
   - 查 `ESP32Servo.cpp:152-165`：`write(angle)` 用 `map(value, 0, 180, min, max)` 轉脉寬；原設定 `attach(pin, 1000, 2000)` 確實要求 1000µs 脉寬跨度（標準 180° 定義）。
   - 結論：韌體指令正確；90° 來自 **脉寬端點與這顆一般 180° 伺服實際機械行程不匹配**（13.11 用 544~2400us 時推過終點堵轉，改 1000~2000us 後會動但只走一半行程，兩個現象一致）。
- 修改的檔案：`config.h`、`servo_c.h`、`servo_c.cpp`、`web.cpp`、`README.md`
- 修改內容（角度與脉寬解耦）：
   - `config.h`：`SERVO_C_MIN/MAX_PULSE_US` 改名為 `SERVO_C_ATTACH_MIN/MAX_PULSE_US = 500/2500`（library 硬極限，避免 `writeMicroseconds()` 被 clamp）；新增 `SERVO_C_LEFT_PULSE_US=600`、`SERVO_C_RIGHT_PULSE_US=2400` 作為可校準端點（安全起點約 162°，不直接推 500/2500us）；新增 `SERVO_C_CAL_PULSES_US[]` 與 `SERVO_C_CAL_STEP_MS`。邏輯角度 0/180 保持不變。
   - `servo_c.cpp`：新增 `servoCAngleToPulse()` / `servoCPulseToAngle()`；`servoCWrite()` 改用 `servoC.writeMicroseconds()` 而非 `write(angle)`；新增 `static servoCLastPulseUs` 並讓所有 Serial 訊息同時印 angle 與 µs；新增非阻塞脉寬校准序列 `servoCCalibration()` / `isServoCCalibrating()`，由 `updateServoC()` 推進；手動左/右、自我測試、校准三者互相取消。
   - `web.cpp`：新增 `/servo-c-cal` route 與頁面「脉寬校准」按鈕（靜態按鈕，`getHTML()` cache key 不變）。
- 新增/修改的 GPIO：無（`SERVO_C_PIN=13` 不變）。
- 新增/修改的控制參數：`SERVO_C_ATTACH_MIN/MAX_PULSE_US=500/2500`、`SERVO_C_LEFT_PULSE_US=600`、`SERVO_C_RIGHT_PULSE_US=2400`、`SERVO_C_CAL_PULSES_US`、`SERVO_C_CAL_STEP_MS=1500`（**均未實機驗證**）。
- 編譯及測試結果：
   - `arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32` 成功（EXIT_CODE=0）。因 Arduino IDE 的 daemon 鎖住預設 build cache，改用獨立的 `--build-path` 編譯，避免 `unlinkat ... used by another process` 與 ESP32Servo `.o` 競態錯誤。
   - Flash 1,178,305 / 1,310,720 bytes（約 89%）；RAM 106,860 / 327,680 bytes（約 32%）。
   - 未做實機燒錄與伺服測試；校准端點與實際 180° 行程仍需實機驗證。
- 判讀／校准方式（下一次實機測試）：
   1. 開機看 `Servo C initialized (..., left=600us, right=2400us, ...)` 確認端點已套用。
   2. 按「左移/右移」，Serial 應印 `angle=0, pulse=600us` / `angle=180, pulse=2400us`；若脉寬正確但行程不足 180°，按「脉寬校准」觀察 600/900/.../2400us 各段的實際位置，找出機構的左右極限。
   3. 將量到的左右極限回填 `SERVO_C_LEFT_PULSE_US` / `SERVO_C_RIGHT_PULSE_US`（預期需比 1000/2000 更寬，但避開 500/2500us 機械終點以免堵轉），重新燒錄後再按左/右確認達 180°。
- 尚未完成的事項：
   - 實機校准脉寬端點，確認左↔右達約 180° 且不嗡嗡堵轉。
   - 若這顆伺服實際行程本來就只有 90°（機構/舵機限制），則不能靠放寬脉寬解決，需改用合適伺服或修改機構。
   - 其餘同第 9 節。

---

### 13.15 2026-12-02 — 電梯改為「按住持續、放開停止」並完全移除虛擬位置

- 需求：電梯按鈕要比照車輪改成按住持續；且不要有任何虛擬位置／軟限位——按下上升就上升，按下下降就下降。
- 實作方式：
  - `elevator.cpp` / `elevator.h`：重寫為**直接控制**，只保留 `elevSpeed`（目前 PWM）與 `elevSource`（0=NONE, 1=WEB, 2=PS4）兩個狀態。
    - 新增共用 `setElevatorManual(speed, sign, source)`，依方向直接輸出 `setMotor(ELEVATOR_IN1, ELEVATOR_IN2, ±mag)`。
    - 新增 `elevatorWebHoldUp()` / `elevatorWebHoldDown()`，以 `ELEVATOR_SPEED` 持續運轉，來源標記為 WEB(1)。
    - PS4 右搖桿仍走 `elevatorSetUp()` / `elevatorSetDown()`，行為（幅度、回死區停止、來源 2）不變，但不再有軟限位。
    - `elevatorStop()` 直接把輸出歸零；`updateElevator()` 保留為空函式供 `updateController()` 既有呼叫。
  - 移除：`elevPosMs`／`elevStartPosMs`／`elevTargetPosMs`／`elevMoveStartMs`／`elevManualStartMs`／`elevManualAcc`／`elevManualSign`／`elevManualSpeedMag`、`updateElevPosition()`、`prepareDirection()`、`nearestLevel()`、`beginMoveToPosition()`、`beginMoveToLevel()`，以及 `elevatorTopWeb()`、`elevatorLadderWeb()`、`elevatorFloorWeb()` 與所有相容別名／舊 up/down API。
  - `config.h`：移除已不用的 `ELEVATOR_RUN_TIME_MS`（`ELEVATOR_SPEED` 保留為 Web 按住輸出）。
  - `web.cpp`：電梯「塔頂／地板」改為 `class="hold"` + `data-cmd`，與車輪共用 `pointerdown`／`pointerup` 機制；新增 `/elev-top-hold`、`/elev-floor-hold` route；移除舊 `/elev-top`、`/elev-floor`、`/elev-ladder`、`/elev-up`、`/elev-down` route。放開按鈕時前端送 `/elev-stop`（只停電梯），避免影響 PS4 車輪控制的 `/stop`（含 `webCommand(0,0)`）被誤送。
- 關鍵正確性說明：Web 按住**不能**直接呼叫 `elevatorSetUp/Down()`，因為那會把來源設為 PS4(2)，而已連線的 PS4 右搖桿在死區時 `handleElevatorPS4()` 會立刻 `elevatorStop()`，導致 Web 按住被誤停。故新增來源為 WEB(1) 的專用函式。
- 修改的檔案：`elevator.h`、`elevator.cpp`、`config.h`、`web.cpp`、`README.md`
- 新增/修改的 GPIO：無（`ELEVATOR_IN1=25`、`ELEVATOR_IN2=26` 不變）。
- 新增/修改的控制參數：移除 `ELEVATOR_RUN_TIME_MS`；`ELEVATOR_SPEED=255` 改為 Web 按住輸出（**未硬體驗證**）。
- 編譯及測試結果：
  - `arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32`（獨立 `--build-path`）成功，`EXIT_CODE=0`。
  - Flash 1,176,317 / 1,310,720 bytes（約 89%）；RAM 106,812 / 327,680 bytes（約 32%）。
  - 未做實機燒錄與電梯測試。
- 安全性提醒：直接控制沒有位置回饋與軟限位，按住不放會持續頂到機構；需由操作者放開或按「停止」，無過電流/堵轉保護。
- 尚未完成的事項：實機驗證按住升降與放開停止、GPIO25/26 輸出、Web/PS4 接管行為；其餘同第 9 節。

---

### 13.16 2026-12-02 — 伺服馬達 A（掃把）改為「旋轉序列 + 強制 90°」

- 需求：Web 新增「強制 90°」按鈕（移動到 90° 後固定在該角度）；原「旋轉 A」改為 0° → 130° → 0°（每段 500ms，結束停在 0°）；兩指令互相中斷。PS4 Cross 維持旋轉，套用新的 3 步序列。
- 修改的檔案：`config.h`、`servo.h`、`servo.cpp`、`web.cpp`、`README.md`
- 新增或修改的 GPIO：無（`SERVO_A_PIN=32` 不變）。
- 新增/修改的控制參數：
  - `SERVO_A_ROTATE_ANGLE`：90 → 130（旋轉序列峰值角度）。
  - 新增 `SERVO_A_FORCE_ANGLE = 90`（強制固定角度）。
  - `SERVO_A_HOLD_TIME_MS = 500` 語意改為「旋轉序列每一步的維持時間」（**未驗證**）。
- 實作方式：
  - `servo.cpp` 狀態機改為三態：`SERVO_A_IDLE`（停在 0°）、`SERVO_A_HOLD_90`（固定在 90°）、`SERVO_A_ROTATING`（序列進行中）。
  - `triggerServoA()` 無條件重新開始：立即寫 0°，由 `updateServo()` 非阻塞地在 500ms 後寫 130°、再 500ms 後寫 0° 並回到 IDLE。
  - 新增 `forceServoA90()`：立即寫 90° 並切到 HOLD_90，`updateServo()` 不再推進，故進行中的旋轉被中斷；之後按旋轉會立即離開 90° 重新執行序列。
  - Web 新增 `/servo-a-90` 路由與「強制 90°」按鈕（靜態內容，`getHTML()` cache key 不變）。
  - PS4 `handleServoPS4()` 仍呼叫 `triggerServoA(2)`，未新增 PS4 的 90° 按鈕（依使用者確認）。
- 安全性說明：未變更車輪、電梯、門、伺服 C 的任何控制語義或仲裁；伺服 A 只寫入自己的 `Servo` 物件。所有角度寫入仍 `constrain(0,180)`；計時沿用 `(long)(millis() - nextAt) < 0` 的非阻塞、可跨越 millis 溢位寫法。
- 編譯及測試結果：
  - `arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32 --build-path <獨立暫存路徑>` 成功（EXIT_CODE=0）。
  - Flash 1,177,025 / 1,310,720 bytes（約 89%）；RAM 106,820 / 327,680 bytes（約 32%）。
  - 未做實機燒錄與伺服 A 測試。
- 尚未完成的事項：
  - 實機驗證伺服 A 腳位、0°/90°/130° 實際機械角度與 500ms 步距是否足夠轉到位。
  - 若 130° 超出機構行程，調整 `SERVO_A_ROTATE_ANGLE`；若 90° 位置與掃把機構不符，調整 `SERVO_A_FORCE_ANGLE`（皆在 `config.h`）。
  - 其餘同第 9 節。

---

### 13.17 2026-12-03 — Web 新增「堆塔」自動序列按鈕

- 需求：Web 新增一個「堆塔」按鈕，按下後依序執行：伺服馬達 A 旋轉一次 → 電梯上升一段時間 → 伺服馬達 C 右移 → 電梯下降一段時間。
- 修改的檔案：`config.h`、`controller.cpp`、`web.cpp`、`stack.h`（新增）、`stack.cpp`（新增）、`README.md`
- 新增/修改的 GPIO：無（完全沿用既有伺服 A/C 與電梯腳位/角度/脉寬）。
- 新增控制參數（皆為**未硬體驗證**的預設值）：
  - `STACK_ELEVATOR_UP_MS = 1500`、`STACK_ELEVATOR_DOWN_MS = 1500`、`STACK_SERVO_C_HOLD_MS = 800`
  - `STACK_SERVO_A_TIMEOUT_MS = 2 × SERVO_A_HOLD_TIME_MS + 500`（安全上限，避免等待伺服 A 時卡死）
- 實作方式：
  - 新增獨立模組 `stack.h` / `stack.cpp`：非阻塞狀態機，`updateStack()` 由 `updateController()` 每圈呼叫；HTTP handler 只呼叫 `stackStart(1)`，**未**使用 `delay()`，故不影響 PS4／Wi-Fi／其他伺服序列的反應速度。
  - 步驟 1 使用既有 `triggerServoA(source)`，並以 `isServoABusy()` 等待 0° → 130° → 0° 序列真正完成才進入下一步（附超越上限的保護）。
  - 步驟 2/4 使用既有 `elevatorWebHoldUp()` / `elevatorWebHoldDown()` + `elevatorStop()`；來源仍是 Web(1)，PS4 右搖桿的接管仲裁語意不變。序列中若電梯來源被外部改變（PS4 接管或手動停止），直接中止序列且不再干涉電梯。
  - 步驟 3 使用既有 `servoMoveRight(source)`，並停留 `STACK_SERVO_C_HOLD_MS` 讓機構實際移動到位（伺服無位置回饋）。
  - 重複按「堆塔」會先停止前一次序列持有的電梯再重新開始，不會殘留電梯運轉。
  - Web 新增 `/stack` route 與橘色「堆塔」按鈕；頁面說明直接顯示 `config.h` 的三個時間（由 `getHTML()` 置換，cache key 不變）。
  - 所有計時使用 `(long)(millis() - at)` 寫法，可正確跨越 `millis()` 溢位。
- 安全性說明：未變更車輪、門、伺服 A/C、電梯任何既有控制語義或仲裁；新模組只呼叫既有公開 API，不直接寫 PWM 或 Servo。重複按下、PS4 接管、手動停止電梯等情境皆有明確處理。
- 編譯及測試結果：
  - `arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32 --build-path <獨立暫存路徑>` 成功（EXIT_CODE=0）。
  - Flash 1,178,909 / 1,310,720 bytes（約 89%）；RAM 106,836 / 327,680 bytes（約 32%）。
  - 未做實機燒錄與堆塔序列測試。
- 尚未完成的事項：
  - 實機驗證電梯上升/下降時間與伺服 C 停留時間是否符合機構；不足時調整 `config.h` 的 `STACK_*_MS`。
  - 其餘同第 9 節。

### 13.18 2026-12-03 — Web 新增「送上去」自動序列按鈕

- 需求：Web 新增一個「送上去」按鈕，按下後依序執行：伺服馬達 A 旋轉一次 → 電梯上升一段時間（不執行右移與下降）。
- 修改的檔案：`stack.h`、`stack.cpp`、`web.cpp`、`README.md`
- 新增/修改的 GPIO 與控制參數：無。電梯上升時間直接沿用 `STACK_ELEVATOR_UP_MS`，不新增重複設定。
- 實作方式：
  - `stack.h` 新增 `StackMode` 列舉（`STACK_MODE_FULL` / `STACK_MODE_UP_ONLY`）；`stackStart()` 增加第二個參數 `mode`，預設仍為 `STACK_MODE_FULL`，故既有 `/stack` 呼叫完全不受影響。
  - `stack.cpp` 共用原有狀態機前兩步驟，不複製邏輯；在「電梯上升計時結束並 `elevatorStop()`」的同一個判定點分流：`UP_ONLY` 直接 `finishStack()` 結束，`FULL` 才繼續伺服 C 右移與電梯下降。
  - `finishStack()` 同時把模式重設為預設值，避免下一次未帶模式的呼叫沿用舊模式；未知列舉值一律視為完整堆塔。
  - Serial 診斷加入序列名稱與正確總步驟數（`送上去 步驟 1/2`、`堆塔 步驟 1/4` 等），便於判讀。
  - Web 新增青色「送上去」按鈕（`/send-up`）與 `%SENDUP_UP_MS%` 說明文字；`getHTML()` 增加一次置換，cache key 不變。
- 安全性說明：未新增第二套序列或更改任何伺服/電梯既有 API 語義；兩按鈕互按時會先釋放前一次持有的電梯再重新開始；PS4 接管中止、電梯來源檢查、`millis()` 溢位處理等非阻塞安全機制維持原樣。
- 編譯及測試結果：
  - `arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32 --build-path <獨立暫存路徑>` 成功（EXIT_CODE=0）。
  - Flash 1,179,681 / 1,310,720 bytes（約 90%）；RAM 106,836 / 327,680 bytes（約 32%）。
  - 未做實機燒錄與「送上去」序列測試。
- 尚未完成的事項：
  - 實機驗證「送上去」的上升時間是否足夠；不足時調整 `STACK_ELEVATOR_UP_MS`。
  - 其餘同第 9 節。

### 13.19 2026-12-03 — Web 新增「電梯維持」按鈕（慢速上升閂鎖）

- 需求：新增 Web「電梯維持」按鍵；按下後電梯持續慢速往上，放開按鈕也維持，直到使用者按下「電梯下降」（頁面「地板」）才解除。
- 修改的檔案：`config.h`、`elevator.h`、`elevator.cpp`、`web.cpp`、`README.md`
- 新增/修改的 GPIO：無（`ELEVATOR_IN1=25`、`ELEVATOR_IN2=26` 不變）。
- 新增的控制參數：`ELEVATOR_HOLD_SPEED = 100`（「電梯維持」慢速上升 PWM，0~255 可調，**未硬體驗證**）。
- 實作方式：
  - `elevator.cpp` 新增 `elevHoldLatch` 狀態與 `elevatorWebHoldLatch()`：呼叫一次即以 `ELEVATOR_HOLD_SPEED` 輸出上升並標記來源 WEB(1)；既有 `setMotor()` 輸出快取讓 PWM 持續維持，不需定時重送。
  - `elevatorWebHoldDown()`（「地板」按鈕）與 `elevatorStop()`（「停止」／放開按住按鈕／PS4 接管／序列結束）皆會解除閂鎖；解除時印 `[ELEV] 電梯維持解除（原因）`，一般停止不列印，避免刷屏。
  - `web.cpp` 新增藍色「電梯維持」按鈕（`/elev-hold`）與說明文字。使用一般 `<a href>` 點擊，**不是** `class="hold"`，故不觸發 `pointerup → /elev-stop`，放開按鈕不會停止電梯。`getHTML()` 未新增動態 token，cache key 不變。
- 安全性說明：未變更車輪、門、伺服 A/C、堆塔／送上去序列的任何控制語義；既有來源仲裁（WEB=1 / PS4=2）、PS4 右搖桿接管、死區不誤停機制全部維持。閂鎖只是「不主動送停止」的狀態標記，不覆寫其他 WEB 指令。
- 編譯及測試結果：
  - `arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32` 成功（`EXIT_CODE=0`）。
  - Flash 1,180,409 / 1,310,720 bytes（約 90%）；RAM 106,836 / 327,680 bytes（約 32%）。
  - 未做實機燒錄與「電梯維持」測試。
- 尚未完成的事項：
  - 實機驗證閂鎖上升速度是否合適；不足時調整 `ELEVATOR_HOLD_SPEED`。
  - 未做實機燒錄與電梯測試。
  - 其餘同第 9 節。

---

### 13.20 2026-12-03 — Web 新增伺服馬達 C「強制 90°」按鈕

- 需求：比照伺服 A 的「強制 90°」，伺服 C 也要能從 Web 移到 90° 後固定在該角度；左右移動功能維持原樣。
- 修改的檔案：`config.h`、`servo_c.h`、`servo_c.cpp`、`web.cpp`、`README.md`
- 新增/修改的 GPIO：無（`SERVO_C_PIN=13` 不變）。
- 新增的控制參數：`SERVO_C_FORCE_ANGLE = 90`（強制固定角度，**未硬體驗證**）。
- 實作方式：
  - `servo_c.cpp` 新增 `forceServoC90(source)`：呼叫既有 `servoCWrite(SERVO_C_FORCE_ANGLE, source)`，與左移/右移一樣中斷進行中的自我測試／脉寬校准序列，並在序列埠印出角度與實際脉寬。
  - 90° 沿用自我測試的同一套角度→脉寬換算（`servoCAngleToPulse()`），因此與既有 90° 定義一致。
  - `web.cpp` 新增 `/servo-c-90` 路由與「強制 90°」按鈕（靜態內容，`getHTML()` cache key 不變）。
  - 未新增 PS4 按鍵（比照伺服 A 的 90° 功能，僅 Web）。
- 安全性說明：未變更車輪、電梯、門、伺服 A、伺服 C 左右移動／測試／校准的任何既有控制語義或仲裁；`forceServoC90()` 只寫入伺服 C 自己的 `Servo` 物件。角度仍 `constrain` 到設定範圍，脉寬仍 `constrain` 到 500~2500us。
- 編譯及測試結果：
  - `arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32 --build-path <獨立暫存路徑>` 成功（`EXIT_CODE=0`）。
  - Flash 1,180,933 / 1,310,720 bytes（約 90%）；RAM 106,836 / 327,680 bytes（約 32%）。
  - 未做實機燒錄與伺服 C「強制 90°」測試。
- 尚未完成的事項：
  - 實機驗證 90° 對應的實際脉寬與機構位置；若位置不符，調整 `config.h` 的 `SERVO_C_FORCE_ANGLE`。
  - 其餘同第 9 節。

### 13.21 2026-12-03 — 堆塔自動序列末段新增伺服馬達 C 左移

- 需求：在既有 Web「堆塔」自動序列的最後新增一步，讓伺服馬達 C 左移；「送上去」維持原兩步驟，不新增此動作。
- 修改的檔案：`stack.cpp`、`stack.h`、`config.h`（僅註解）、`web.cpp`（頁面說明／註解）、`README.md`
- 新增或修改的 GPIO 與控制參數：無。左移停留時間沿用既有 `STACK_SERVO_C_HOLD_MS = 800`，不新增重複設定。
- 實作方式：
  - `stack.cpp` 新增第五態 `STACK_STEP_SERVO_C_LEFT`；在「電梯下降計時結束並 `elevatorStop()`」之後呼叫既有 `servoMoveLeft(stackSource)`，停留 `STACK_SERVO_C_HOLD_MS`（使用可跨越 `millis()` 溢位的 `(long)(now - at)` 寫法）後 `finishStack()`。
  - `stackTotalSteps()` 的 FULL 模式由 4 改為 5（UP_ONLY 仍為 2）；Serial 步驟 3/4、4/4 改為 3/5、4/5，新增 5/5 與完成訊息。
  - 新步驟不驅動電梯，故不做 `elevatorTakenOver()` 檢查；`stopOwnElevator()` 亦僅在電梯運轉態動作，重新啟動行為不變。
  - `UP_ONLY` 在步驟 2 結束的原有分流完全不變，仍不執行伺服 C 右移／左移與電梯下降。
- 安全性說明：未變更車輪、電梯、伺服 A/C、門的任何既有控制語義或仲裁；新步驟只呼叫既有公開 `servoMoveLeft()`，與原本右移步驟對稱。另一獨立複查（subagent）已確認兩模式流程、計時、仲裁與格式字串皆正確，無遺漏的 live 文件或舊引用。
- 編譯及測試結果：
  - `arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32 --build-path <獨立暫存路徑>` 成功（EXIT_CODE=0，無錯誤輸出）。
  - Flash 1,181,149 / 1,310,720 bytes（約 90%）；RAM 106,836 / 327,680 bytes（約 32%，與修改前相同，未新增全域狀態）。
  - build 輸出置於獨立暫存路徑，未於專案根目錄產生 `build/`。
  - 未做實機燒錄與堆塔序列測試。
- 尚未完成的事項：
  - 實機驗證新增的左移停留時間是否足夠；不足時調整 `config.h` 的 `STACK_SERVO_C_HOLD_MS`（同時影響右移停留）。
  - 其餘同第 9 節。

---

### 13.22 2026-12-04 — 伺服馬達 C 左右移動後自動回到 SERVO_C_FORCE_ANGLE

- 需求：伺服馬達 C 的左右移動在**任何操作**（Web 按鈕／PS4 D-pad／堆塔序列）完成後，都要回到 `SERVO_C_FORCE_ANGLE`，不再停在端點。
- 修改的檔案：`config.h`、`servo_c.h`、`servo_c.cpp`、`web.cpp`、`stack.h`、`stack.cpp`、`README.md`
- 新增或修改的 GPIO：無（`SERVO_C_PIN=13` 不變）。
- 新增的控制參數：`SERVO_C_RETURN_HOLD_MS = 800`（端點停留後自動回中的等待時間，待硬體驗證）。
- 實作方式：
  - 在 `servo_c.cpp` 集中實作：`servoMoveLeft()/servoMoveRight()` 寫入端點後武裝回中計時，`updateServoC()` 以 `(long)(millis() - at) < 0` 非阻塞地在 800ms 後呼叫 `servoCWrite(SERVO_C_FORCE_ANGLE, servoCSource)`，並印出 `Servo C auto-returned to ...`。
  - 因為統一在入口實作，Web（`/servo-c-left`、`/servo-c-right`）、PS4（D-pad 邊緣觸發）與堆塔序列（步驟 3 右移、步驟 5 左移）全部自動涵蓋；呼叫端不需要修改。堆塔原先的 `STACK_SERVO_C_HOLD_MS=800` 仍做步驟等待，語意不同但預設值一致。
  - `forceServoC90()`／`servoCTest()`／`servoCCalibration()` 啟動時會取消尚待執行的回中，診斷序列不被插入干擾。自我測試末步由硬編碼 90° 改為 `SERVO_C_FORCE_ANGLE`；脉寬校准在最後一段脉寬完整停留 1.5 秒後也武裝回中。首步 90° 診斷探測點與校准脉寬序列本身維持原樣。
  - Web 頁面說明改用 `%C_RETURN_MS%`／`%C_FORCE_ANGLE%` 兩個 token 顯示實際設定值；兩者皆為編譯期常數，`getHTML()` cache key 不需變動。
- 安全性說明：未變更車輪、電梯、門、伺服 A 的任何控制語義或仲裁；伺服 C 只寫入自己的 `Servo` 物件，角度仍 `constrain` 到設定範圍、脉寬仍 `constrain` 到 500~2500us。未 attach 成功時不武裝回中。
- 編譯及測試結果：`arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32 --build-path <獨立暫存路徑>` 成功（`EXIT_CODE=0`，無錯誤輸出）。Flash 1,181,801 / 1,310,720 bytes（約 90%）；RAM 106,844 / 327,680 bytes（約 32%）。另以 `--warnings default` 獨立複驗亦通過（`EXIT_CODE=0`，無警告／錯誤）。未做實機燒錄與伺服 C 測試。
- 尚未完成的事項：實機驗證 800ms 是否足夠讓伺服走到端點再回中；不足時調整 `SERVO_C_RETURN_HOLD_MS`（若堆塔機構也需同步，一併評估 `STACK_SERVO_C_HOLD_MS`）。其餘同第 9 節。

---

### 13.23 2026-12-04 — 電梯虛擬位置與「塔頂／地板」自動定位按鈕

- 需求：新增電梯虚拟位置（假設運轉速度穩定，初始在塔頂）；原按住上升／下降兩鍵改名「上升／下降」；新增「塔頂／地板」兩鍵，按一次即依虚拟位置自動運轉到定位；按「上升／下降／電梯維持」等其他升降鍵則重置虚拟位置到塔頂（假設操作者已手動回到塔頂才再用自動定位，避免機構位置與時間位置不一致）。
- 修改的檔案：`config.h`、`elevator.h`、`elevator.cpp`、`web.cpp`、`README.md`
- 新增或修改的 GPIO：無（`ELEVATOR_IN1=25`、`ELEVATOR_IN2=26` 不變）。
- 新增的控制參數：`ELEVATOR_RUN_TIME_MS = 2000`（虚拟位置地板↔塔頂全程時間，**未硬體驗證**；請依實機全程時間調整）；`ELEVATOR_SPEED` 由 255 調整為 220；`STACK_ELEVATOR_UP_MS`／`STACK_ELEVATOR_DOWN_MS` 不再各自硬編 1500，改為一同沿用 `ELEVATOR_RUN_TIME_MS`（堆塔上升＝塔頂、下降＝地板，共用同一全程時間）。另修正 README 舊記載的 `ELEVATOR_HOLD_SPEED = 100` 與程式不符（實際為 250，本次未改程式值）。
- 實作方式：
  - `elevator.cpp` 新增 `elevPosMs`（0=地板、`ELEVATOR_RUN_TIME_MS`=塔頂，開機=塔頂）與自動定位狀態機（`elevAutoMoveActive/TargetMs/Dir/StartTimeMs/StartPosMs`）。`refreshElevVirtualPosition()` 以 `(long)(now - start) * dir` 線性推算並 clamp，可跨越 `millis()` 溢位；`updateElevator()` 每圈推進，抵達時精確落在目標並 `elevatorStop()`。
  - 新增公開 API：`elevatorMoveToTop()`／`elevatorMoveToFloor()`（Web 單鍵自動定位）、`elevatorResetVirtualPositionToTop()`（取消自動定位＋重置塔頂）、`getElevatorVirtualPositionMs()`（診斷用）。
  - 新增純輸出 helper `setElevatorOutput()`（含 label 記錄），手動 `setElevatorManual()` 與自動定位共用；`setElevatorManual()` 只取消自動定位並保留推估值，**不重置**虚拟位置。
  - 重置來源：Web `/elev-top-hold`（上升）、`/elev-floor-hold`（下降）、`/elev-hold`（電梯維持）handler 先呼叫重置；PS4 `elevatorSetUp/Down()` 內部呼叫重置。手動按鈕按住時每圈呼叫，重置訊息去重避免刷屏。
  - 停止語意（經使用者確認）：在自動定位中按「停止」或 `/stop` 會中止定位但**保留目前推估值**，故下次按塔頂／地板會從該處繼續；不同於手動升降的一律重置塔頂。
  - 已達目標再按同一目標鍵（含重複連點、或先按「電梯維持」後按「塔頂」）：提前返回前先 `releaseElevHoldLatch("自動定位")`，且若馬達仍在輸出（`elevSpeed != 0`）呼叫 `elevatorStop()`，避免取消自動定位後無人關閉馬達、或閂鎖未解除。
  - `web.cpp`：按住鍵標籤改為「上升／下降」（`data-cmd` 仍為 `/elev-top-hold`／`/elev-floor-hold`，`data-release="/elev-stop"` 不變）；新增青色 `.goto-btn`「塔頂／地板」一般點擊鍵與 `/elev-top`／`/elev-floor` 路由；更新頁面說明。無新增動態 token，`getHTML()` cache key 維持 mode/speed/status 不變。
- 安全性說明：未變更車輪、門、伺服 A/C、堆塔／送上去序列的任何控制語義或仲裁。堆塔／送上去仍呼叫 `elevatorWebHoldUp/Down()`，不重置虚拟位置；若序列介入進行中的自動定位，只取消定位並保留推估值。PS4 右搖桿仲裁（Web/自動來源不被死區誤停、搖桿可接管）維持原樣。
- 獨立複查：以 subagent 唯讀審查 diff，發現並修正兩個邊界問題（已達目標提前返回未停馬達、未解除閂鎖）；其餘檢查（printf 格式、宣告一致性、溢位、路由、cache、仲裁）皆通過。
- 編譯及測試結果：`arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32 --build-path <獨立暫存路徑> --warnings default` 成功（`EXIT_CODE=0`，無警告／錯誤）。修正邊界問題前 Flash 1,183,693 / 1,310,720 bytes（約 90%）、RAM 106,860 / 327,680 bytes（約 32%）；修正後已再次編譯確認。未做實機燒錄與電梯測試。
- 尚未完成的事項：實機驗證虚拟位置全程時間（`ELEVATOR_RUN_TIME_MS`）與機構實際行程一致；驗證「塔頂／地板」自動定位抵達停止、手動重置、停止保留位置、PS4 接管與堆塔序列不受影響。其餘同第 9 節。

---

### 13.24 2026-12-05 — 網頁電梯移除「塔頂／地板」按鈕並重新排版

- 需求：移除網頁電梯卡片的「塔頂」／「地板」兩個按鍵，重新排版並優化手持操作體驗；後端與其他功能不得受影響。
- 修改的檔案：`web.cpp`、`README.md`
- 新增或修改的 GPIO：無（`ELEVATOR_IN1=25`、`ELEVATOR_IN2=26` 不變）。
- 新增或修改的控制參數：無。
- 實作方式：
  - `web.cpp`：電梯卡片移除 `<a href="/elev-top">`／`<a href="/elev-floor">` 兩顆按鈕；`.elev` grid 由 3 欄 × 2 列改為 2 欄 × 2 列，剩餘「上升／下降／停止／維持上升」四鍵排成整齊 2×2，單鍵觸控面積更大。
  - 電梯卡片提示由「升降按住・塔頂/地板單鍵定位」改為「升降按住・放開即停」，與實際操作一致。
  - 保留 `/elev-top`／`/elev-floor` 路由、`elevatorMoveToTop()`／`elevatorMoveToFloor()`、虛擬位置與 `updateElevator()`：外部 API、停止語意與 PS4 仲裁仍使用這套機制，移除按鈕不改變其行為。
  - `.goto` 樣式仍由「送上去」按鈕使用，故未刪除；按住（`pointerdown`／`pointerup`）與 `<a href>` 點擊委派、`getHTML()` cache key 皆未變動。
- 安全性說明：未變更車輪、門、伺服 A/C、堆塔／送上去序列、PS4 仲裁與電梯 firmware 的任何控制語義；僅調整兩個 UI 元件、排版與提示文字。
- 文件同步：第 1 節功能摘要、4.2 應用層協定、4.3 路由表、7.4 電梯小節標註這兩個路由為「僅 API，網頁無按鈕」；第 13 節新增本紀錄。
- 編譯及測試結果：`arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32 --build-path <獨立暫存路徑> --warnings default` 成功（`EXIT_CODE=0`，無警告／錯誤）。Flash 1,180,985 / 1,310,720 bytes（約 90%）；RAM 106,860 / 327,680 bytes（約 32%）。未做實機燒錄與電梯測試。
- 尚未完成的事項：實機確認 2×2 排版在目標手機解析度下的可按性；其餘同第 9 節。

---

## 14. 維護規則（給未來 Cline）

1. 新增功能前，先補本 README 的 assumptions / hardware constraints。
2. 任何 GPIO 變更，必須同步更新第 6 節與第 13 節。
3. 任何控制參數變更，必須同步更新第 10 節。
4. 只標示程式碼中真實存在的功能為已完成；不得將設計意圖標為已完成。
5. 完成後至少做一次 `arduino-cli compile --fqbn esp32-bluepad32:esp32:esp32`，並將結果記錄第 13 節。
6. 本文件不推測硬體接線；未驗證 wiring 必須在 README 或組裝圖明確標記「未驗證」。



### 開發工具執行規則

每次執行編譯前，必須先閱讀 README 第 12 章。

不得自行猜測開發工具的安裝路徑。

不得使用全磁碟遞迴搜尋來尋找已知的工具。

若工具路徑已記錄，直接使用記錄的路徑。

若工具無法執行，請回報錯誤並停止，不可反覆嘗試不同安裝方式。

任何編譯逾時都必須先確認原程序狀態，避免重複執行。