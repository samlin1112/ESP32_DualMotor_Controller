#pragma once

// ==================== Wi-Fi ====================
// 請填入自己的手機熱點或 Wi-Fi 資訊
#define WIFI_SSID     "vivo X90"
#define WIFI_PASSWORD "248163264128256"

// ==================== DRV8833 腳位 ====================

// 左馬達
constexpr int MOTOR_LEFT_IN1 = 5;
constexpr int MOTOR_LEFT_IN2 = 18;

// 右馬達
constexpr int MOTOR_RIGHT_IN1 = 19;
constexpr int MOTOR_RIGHT_IN2 = 21;

// ==================== PS4 / 搖桿設定 ====================

constexpr int JOYSTICK_DEAD_ZONE = 35;
constexpr int TAKEOVER_THRESHOLD = 45;

// PWM 範圍：0~255
constexpr int MOTOR_PWM_MAX = 255;

// DC 馬達 PWM 頻率（Hz）。
// 20000（20kHz）為直流馬達常用頻率：可消除低速時的可聞嘯叫，並讓小 PWM 輸出較平順。
// 若實機運轉異常，設 0 可還原為 Arduino core 預設頻率（約 1kHz）。
constexpr unsigned int MOTOR_PWM_FREQUENCY_HZ = 20000;

// ==================== 電梯（待硬體驗證） ====================
// 以下 GPIO 為預設值，請依實際接線修改
constexpr int ELEVATOR_IN1 = 25;
constexpr int ELEVATOR_IN2 = 26;
constexpr int ELEVATOR_SPEED = 245;           // Web 按住升降的 PWM 0~255，待驗證
// 「電梯維持」按鈕的慢速上升 PWM（按一次即持續上升，放開也維持；
// 直到按「下降」或「停止」才解除）。若實機速度太快，調低此值（0~255）。
constexpr int ELEVATOR_HOLD_SPEED = 250;      // 電梯維持的慢速上升 PWM 0~255，待驗證
// 電梯虛擬位置：地板↔塔頂完整行程的推估時間（毫秒）。假設運轉速度穩定，
// 以時間線性推算位置；0 = 地板，ELEVATOR_RUN_TIME_MS = 塔頂。
// 開機與任何手動升降（上升／下降／電梯維持／PS4 右搖桿）後一律重置為塔頂，
// 即假設操作者已手動回到塔頂才再次使用「塔頂／地板」自動定位按鈕。
// 無位置回饋，此值為待硬體驗證的預設值，請依實機全程時間調整。
constexpr unsigned long ELEVATOR_RUN_TIME_MS = 2000;

// ==================== 伺服馬達 A(掃把) ====================
// 注意：以下 GPIO 與角度/時間皆為預設值，尚未硬體驗證，請依實際接線修改。
constexpr int SERVO_A_PIN = 32;                    // ESP32Servo 建議使用的 PWM 腳位
constexpr int SERVO_A_HOME_ANGLE = 0;             // 原位／旋轉序列起點與終點
constexpr int SERVO_A_ROTATE_ANGLE = 130;         // 旋轉序列峰值角度（0° → 130° → 0°）
constexpr int SERVO_A_FORCE_ANGLE = 90;           // 「強制 90°」按鈕的固定角度（按到為止不自動復原）
// 旋轉序列每一步的維持時間：0° →(500ms)→ 130° →(500ms)→ 0°。
constexpr unsigned long SERVO_A_HOLD_TIME_MS = 500;

// ==================== 伺服馬達 B（門 Door，待硬體驗證） ====================
// 注意：以下 GPIO 與角度皆為預設值，尚未硬體驗證，請依實際接線修改
constexpr int SERVO_B_PIN = 33;                    // ESP32Servo 建議使用的 PWM 腳位
constexpr int SERVO_B_HOME_ANGLE = 0;             // 關門（原位）
constexpr int SERVO_B_OPEN_ANGLE = 120;           // 開門旋轉角度

// ==================== 伺服馬達 C（左右移動，待硬體驗證） ====================
// 按「左」移到 SERVO_C_LEFT_ANGLE、按「右」移到 SERVO_C_RIGHT_ANGLE，
// 端點停留 SERVO_C_RETURN_HOLD_MS 後自動回到 SERVO_C_FORCE_ANGLE（任何來源皆適用）。
// 注意：以下 GPIO 與角度皆為預設值，尚未硬體驗證，請依實際接線修改
constexpr int SERVO_C_PIN = 13;                    // ESP32Servo PWM 腳位（未與既有腳位衝突的預設值）

// 角度與脉寬已解耦：角度是邏輯值（顯示/自我測試用），實際脉寬由下面兩個端點決定。
// 實測 1000~2000us 時這顆伺服只走 90°，代表其完整 180° 行程需要更寬的脉寬跨度；
// 故 attach 範圍放寬到 ESP32Servo 允許的 500~2500us，再由 LEFT/RIGHT_PULSE_US 決定端點。
// 初始端點取 600/2400us（約 162°）為安全起點，避免直接推到 500/2500us 機械終點造成堵轉。
constexpr int SERVO_C_ATTACH_MIN_PULSE_US = 500;   // ESP32Servo attach 下限（library 硬極限）
constexpr int SERVO_C_ATTACH_MAX_PULSE_US = 2500;  // ESP32Servo attach 上限（library 硬極限）
constexpr int SERVO_C_LEFT_PULSE_US = 600;         // 「左」實際脉寬（us），實機校准後調整
constexpr int SERVO_C_RIGHT_PULSE_US = 2400;       // 「右」實際脉寬（us），實機校准後調整

constexpr int SERVO_C_LEFT_ANGLE = 0;              // 「左」邏輯角度
constexpr int SERVO_C_RIGHT_ANGLE = 110;           // 「右」邏輯角度（與左相差 110°）
constexpr int SERVO_C_FORCE_ANGLE = 60;            // 「強制 中間」按鈕的固定角度（按到為止不自動復原）

// 左移／右移後的自動回中：先停在端點 SERVO_C_RETURN_HOLD_MS，讓伺服實際轉到位，
// 再自動回到 SERVO_C_FORCE_ANGLE（任何觸發來源皆適用：Web／PS4／堆塔序列）。
// 伺服無位置回饋，時間為待硬體驗證的預設值：太短會還沒到端點就回中，太長會拖慢下一次操作。
// 注意：堆塔序列本身另有 STACK_SERVO_C_HOLD_MS（同樣 800ms）做步驟等待，兩者語意不同但預設值一致。
constexpr unsigned long SERVO_C_RETURN_HOLD_MS = 800;

// 脉寬校准序列：非阻塞，每個脉寬停留 SERVO_C_CAL_STEP_MS，肉眼量出實際行程後回填端點。
constexpr int SERVO_C_CAL_PULSES_US[] = {600, 900, 1200, 1500, 1800, 2100, 2400};
constexpr unsigned long SERVO_C_CAL_STEP_MS = 1500;

// ==================== 堆塔序列（Web「堆塔」按鈕） ====================
// 順序：伺服 A 旋轉一次 → 電梯上升 → 伺服 C 右移 → 電梯下降 → 停止電梯 → 伺服 C 左移。
// 系統沒有位置回饋，以下時間皆為待硬體驗證的預設值，請依實機機構調整。
constexpr unsigned long STACK_ELEVATOR_UP_MS = ELEVATOR_RUN_TIME_MS;    // 電梯上升運轉時間
constexpr unsigned long STACK_ELEVATOR_DOWN_MS = ELEVATOR_RUN_TIME_MS;  // 電梯下降運轉時間
constexpr unsigned long STACK_SERVO_C_HOLD_MS = 800;    // 伺服 C 右移／左移後停留，讓伺服轉到位

// 等待伺服 A 旋轉序列完成的安全上限（正常為 2 × SERVO_A_HOLD_TIME_MS）。
// 序列異常時仍可繼續後續步驟，不會卡死。
constexpr unsigned long STACK_SERVO_A_TIMEOUT_MS =
    2UL * SERVO_A_HOLD_TIME_MS + 500;
