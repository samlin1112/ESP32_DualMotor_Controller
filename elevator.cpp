#include <Arduino.h>

#include "config.h"
#include "motor.h"
#include "elevator.h"

// ==================== 電梯狀態 ====================
// 手動升降：直接輸出 PWM，按住即運轉、放開即停；每次手動操作都把虛擬位置重置為塔頂。
// 自動定位（Web「塔頂／地板」）：依虛擬位置與穩定速度假設，以時間線性推算位置，
// 抵達目標即自動停止；任何手動升降或停止皆可取消。

enum ElevatorSource {
  ELEV_SOURCE_NONE,
  ELEV_SOURCE_WEB,
  ELEV_SOURCE_PS4
};

static int elevSpeed = 0;  // 目前 PWM 輸出：-255..255（0 = 停止）
static ElevatorSource elevSource = ELEV_SOURCE_NONE;

// Web「電梯維持」閂鎖：slow 上升中，放開按鈕也不停止，
// 直到按下「下降」（elevatorWebHoldDown）或任何停止（elevatorStop）解除。
static bool elevHoldLatch = false;

// ==================== 虛擬位置（假設運轉速度穩定，以時間推算） ====================
// 0 = 地板；ELEVATOR_RUN_TIME_MS = 塔頂。開機為塔頂。
// 只有「塔頂／地板」自動定位會推進此值；手動升降一律重置為塔頂
// （假設操作者已手動回到塔頂才再次使用自動定位）。
static unsigned long elevPosMs = ELEVATOR_RUN_TIME_MS;

// 自動定位狀態（非阻塞，由 updateElevator() 推進）
static bool elevAutoMoveActive = false;
static unsigned long elevAutoTargetMs = 0;   // 0 = 地板, ELEVATOR_RUN_TIME_MS = 塔頂
static int elevAutoDir = 0;                  // +1 = 上升, -1 = 下降
static unsigned long elevAutoStartTimeMs = 0;
static unsigned long elevAutoStartPosMs = 0;

// ==================== Serial 診斷輸出 ====================
// 只在「輸出值改變」時列印，避免主迴圈自由運轉時刷屏。
// 停機（PWM=0）一律立刻記錄；其餘變化最多每 150ms 記錄一次，
// 若因節流未記錄，elevLoggedSpeed 不更新，下一圈會再嘗試補印。

static int elevLoggedSpeed = -1000;      // 上一次已記錄的輸出（-1000 = 從未記錄）
static unsigned long elevLogMs = 0;      // 上一次列印時間

static void setElevatorMotor(int speed) {
  if (speed != elevLoggedSpeed) {
    unsigned long now = millis();
    if (speed == 0 || now - elevLogMs >= 150) {
      elevLogMs = now;
      elevLoggedSpeed = speed;
      Serial.printf("[ELEV] 馬達輸出 PWM=%d（GPIO%d / GPIO%d）\n",
                    speed, ELEVATOR_IN1, ELEVATOR_IN2);
    }
  }
  setMotor(ELEVATOR_IN1, ELEVATOR_IN2, speed);
}

// ==================== 虛擬位置核心 ====================

// 依自動定位的起始時間／位置與方向，線性更新目前虛擬位置。
// 使用 unsigned 差值，可正確跨越 millis() 溢位；結果 clamp 在 [0, RUN_TIME]。
static void refreshElevVirtualPosition(unsigned long now) {
  if (!elevAutoMoveActive) return;

  long next = (long)elevAutoStartPosMs + (long)(now - elevAutoStartTimeMs) * elevAutoDir;
  if (next < 0) next = 0;
  if (next > (long)ELEVATOR_RUN_TIME_MS) next = ELEVATOR_RUN_TIME_MS;
  elevPosMs = (unsigned long)next;
}

// 取消進行中的自動定位：先把位置更新到取消當下，避免位置停在起始值。
static void cancelElevAutoMove() {
  if (!elevAutoMoveActive) return;
  refreshElevVirtualPosition(millis());
  elevAutoMoveActive = false;
}

// 純輸出：設定 PWM 與來源，並以 label 記錄；不處理自動定位／虛擬位置。
static void setElevatorOutput(int speed, int sign, ElevatorSource source, const char* label) {
  int mag = constrain(speed, 0, MOTOR_PWM_MAX);
  if (mag < 1) mag = 1;

  int output = (sign > 0) ? mag : -mag;

  // 只在方向/來源/幅度改變時列印，避免右搖桿每圈呼叫造成刷屏
  if (elevSpeed != output || elevSource != source) {
    Serial.printf("[ELEV] %s %s（PWM=%d）\n",
                  label, (sign > 0) ? "上升" : "下降", mag);
  }

  elevSpeed = output;
  elevSource = source;
  setElevatorMotor(output);
}

// 手動輸出：任何手動升降介入都取消正在進行的自動定位（保留目前推估位置）。
// 是否把虛擬位置重置為塔頂由呼叫端依操作語意決定；堆塔／送上去序列呼叫
// elevatorWebHoldUp/Down() 時不重置，故不受自動定位功能影響。
static void setElevatorManual(int speed, int sign, ElevatorSource source) {
  if (elevAutoMoveActive) {
    cancelElevAutoMove();
    Serial.println("[ELEV] 自動定位被手動輸出取消");
  }
  setElevatorOutput(speed, sign, source,
                    (source == ELEV_SOURCE_WEB) ? "Web 按住" : "PS4 右搖桿");
}

// 解除「電梯維持」閂鎖；只有在真的處於閂鎖狀態時才列印，避免一般停止刷屏。
static void releaseElevHoldLatch(const char* reason) {
  if (elevHoldLatch) {
    elevHoldLatch = false;
    Serial.printf("[ELEV] 電梯維持解除（%s）\n", reason);
  }
}

// ==================== 初始化 ====================

void initElevator() {
  // 與車輪馬達相同的 PWM 初始化（含頻率、開機先輸出 0%）
  initDcMotorPins(ELEVATOR_IN1, ELEVATOR_IN2);

  elevSpeed = 0;
  elevSource = ELEV_SOURCE_NONE;
  elevHoldLatch = false;

  elevPosMs = ELEVATOR_RUN_TIME_MS;   // 開機假設在塔頂
  elevAutoMoveActive = false;
  elevAutoTargetMs = 0;
  elevAutoDir = 0;
  elevAutoStartTimeMs = 0;
  elevAutoStartPosMs = 0;

  elevLoggedSpeed = -1000;   // 強制第一筆輸出一定會列印（開機自檢）
  elevLogMs = 0;

  Serial.printf("[ELEV] Elevator initialized. GPIO%d/GPIO%d, PWM=%d（虛擬位置初始=塔頂 %lu ms）\n",
                ELEVATOR_IN1, ELEVATOR_IN2, ELEVATOR_SPEED, ELEVATOR_RUN_TIME_MS);
  setElevatorMotor(0);
}

// ==================== 手動升降（PS4 右搖桿 / Web 按住） ====================

// 呼叫即依方向輸出 PWM 並持續運轉，直到 elevatorStop()／
// 搖桿回死區／網頁放開按鈕為止。每次呼叫都重置虛擬位置為塔頂。
void elevatorSetUp(int speed) {
  elevatorResetVirtualPositionToTop();
  setElevatorManual(speed, 1, ELEV_SOURCE_PS4);
}

void elevatorSetDown(int speed) {
  elevatorResetVirtualPositionToTop();
  setElevatorManual(speed, -1, ELEV_SOURCE_PS4);
}

void elevatorWebHoldUp() {
  setElevatorManual(ELEVATOR_SPEED, 1, ELEV_SOURCE_WEB);
}

void elevatorWebHoldDown() {
  releaseElevHoldLatch("下降");   // 按下「下降」即解除「電梯維持」閂鎖
  setElevatorManual(ELEVATOR_SPEED, -1, ELEV_SOURCE_WEB);
}

// Web「電梯維持」：閂鎖慢速上升。呼叫一次即持續運轉，放開按鈕也不停，
// 直到 elevatorWebHoldDown() 或 elevatorStop() 解除閂鎖。
// 來源仍為 WEB(1)，故已連線且位於死區的 PS4 右搖桿不會誤停，
// 而 PS4 右搖桿有操作時仍能照既有 arbitration 接管。
void elevatorWebHoldLatch() {
  if (!elevHoldLatch) {
    Serial.println("[ELEV] 電梯維持：閂鎖慢速上升（按下降或停止解除）");
  }
  elevHoldLatch = true;
  setElevatorManual(ELEVATOR_HOLD_SPEED, 1, ELEV_SOURCE_WEB);
}

// ==================== 虛擬位置重置（手動操作） ====================

void elevatorResetVirtualPositionToTop() {
  bool hadAuto = elevAutoMoveActive;
  cancelElevAutoMove();

  // 搖桿按住時每圈都會呼叫，只在位置真的改變（或剛取消自動定位）時列印。
  if (hadAuto || elevPosMs != ELEVATOR_RUN_TIME_MS) {
    elevPosMs = ELEVATOR_RUN_TIME_MS;
    Serial.println("[ELEV] 虛擬位置重置為塔頂（手動操作）");
  }
}

// ==================== 自動定位（Web「塔頂／地板」） ====================

static void beginElevatorAutoMove(unsigned long targetMs, int dir) {
  Serial.printf("[ELEV] 自動定位：%s（目前=%lu ms，目標=%lu ms，預計 %lu ms）\n",
                (dir > 0) ? "上升至塔頂" : "下降至地板",
                elevPosMs, targetMs,
                (dir > 0) ? (ELEVATOR_RUN_TIME_MS - elevPosMs) : elevPosMs);

  elevAutoTargetMs = targetMs;
  elevAutoDir = dir;
  elevAutoStartTimeMs = millis();
  elevAutoStartPosMs = elevPosMs;
  elevAutoMoveActive = true;

  // 直接使用純輸出（不經 setElevatorManual，避免取消自己剛建立的自動定位）。
  setElevatorOutput(ELEVATOR_SPEED, dir, ELEV_SOURCE_WEB, "Web 自動定位");
}

void elevatorMoveToTop() {
  // cancelElevAutoMove() 內部已依據開始時間刷新位置，不需再重複取 millis()。
  cancelElevAutoMove();
  releaseElevHoldLatch("自動定位");

  if (elevPosMs >= ELEVATOR_RUN_TIME_MS) {
    elevPosMs = ELEVATOR_RUN_TIME_MS;
    // 已達目標：若前一次自動定位／電梯維持／手動按住仍在輸出，必須停下，
    // 否則已取消自動定位的狀態下沒有人會再關閉馬達。
    if (elevSpeed != 0) elevatorStop();
    Serial.println("[ELEV] 已在塔頂，無需移動");
    return;
  }

  beginElevatorAutoMove(ELEVATOR_RUN_TIME_MS, 1);
}

void elevatorMoveToFloor() {
  cancelElevAutoMove();
  releaseElevHoldLatch("自動定位");

  if (elevPosMs == 0) {
    // 同上：確保馬達不會在已達目標後繼續運轉。
    if (elevSpeed != 0) elevatorStop();
    Serial.println("[ELEV] 已在地板，無需移動");
    return;
  }

  beginElevatorAutoMove(0, -1);
}

// ==================== 強制停止 ====================

void elevatorStop() {
  if (elevAutoMoveActive) {
    cancelElevAutoMove();
    Serial.println("[ELEV] 停止：自動定位中止，虛擬位置保留目前推估值");
  }

  releaseElevHoldLatch("停止");   // 任何明確停止都解除「電梯維持」閂鎖

  if (elevSpeed != 0) {
    Serial.printf("[ELEV] 停止（原輸出=%d，來源=%d）\n",
                  elevSpeed, (int)elevSource);
  }

  elevSpeed = 0;
  elevSource = ELEV_SOURCE_NONE;
  setElevatorMotor(0);
}

// ==================== 定時檢查：推進自動定位 ====================

void updateElevator() {
  if (!elevAutoMoveActive) return;

  unsigned long now = millis();
  refreshElevVirtualPosition(now);

  bool reached = (elevAutoDir > 0) ? (elevPosMs >= elevAutoTargetMs)
                                   : (elevPosMs <= elevAutoTargetMs);
  if (!reached) return;

  // 精確落在目標並停止（elevAutoMoveActive 已清除，elevatorStop() 不會再改位置）。
  elevPosMs = elevAutoTargetMs;
  elevAutoMoveActive = false;
  elevatorStop();

  Serial.printf("[ELEV] 抵達%s，虛擬位置=%lu ms，電梯已停止\n",
                (elevAutoTargetMs == ELEVATOR_RUN_TIME_MS) ? "塔頂" : "地板", elevPosMs);
}

// ==================== 狀態查詢 ====================

int getElevatorSource() {
  return (int)elevSource;
}

unsigned long getElevatorVirtualPositionMs() {
  return elevPosMs;
}
