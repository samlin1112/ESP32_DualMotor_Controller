#include <Arduino.h>

#include "config.h"
#include "motor.h"
#include "elevator.h"

// ==================== 電梯狀態 ====================

enum ElevatorState {
  ELEV_STOP,
  ELEV_UP,
  ELEV_DOWN
};

enum ElevatorSource {
  ELEV_SOURCE_NONE,
  ELEV_SOURCE_WEB,
  ELEV_SOURCE_PS4
};

static const unsigned long ELEV_LEVEL_POS_MS[2] = {
  0UL,                    // 低樼（地板）
  ELEVATOR_RUN_TIME_MS    // 高樼（塔頂）
};

static ElevatorState elevState = ELEV_STOP;
static ElevatorSource elevSource = ELEV_SOURCE_NONE;
static bool elevAutoStop = false;
static unsigned long elevEndTime = 0;

static long elevPosMs = 0;
static long elevStartPosMs = 0;
static long elevTargetPosMs = 0;
static unsigned long elevMoveStartMs = 0;

static unsigned long elevManualStartMs = 0;
static long elevManualAcc = 0;   // 殘差累積器（單位：ms×PWM），避免整數截斷位移誤差
static int elevManualSign = 0;
static int elevManualSpeedMag = 0;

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

// ==================== 初始化 ====================

void initElevator() {
  // 與車輪馬達相同的 PWM 初始化（含頻率、開機先輸出 0%）
  initDcMotorPins(ELEVATOR_IN1, ELEVATOR_IN2);

  elevState = ELEV_STOP;
  elevSource = ELEV_SOURCE_NONE;
  elevAutoStop = false;
  elevEndTime = 0;

  elevPosMs = 0;
  elevStartPosMs = 0;
  elevTargetPosMs = 0;
  elevMoveStartMs = 0;
  elevManualStartMs = 0;
  elevManualAcc = 0;
  elevManualSign = 0;
  elevManualSpeedMag = 0;

  elevLoggedSpeed = -1000;   // 強制第一筆輸出一定會列印（開機自檢）
  elevLogMs = 0;

  Serial.printf("[ELEV] Elevator initialized. GPIO%d/GPIO%d, PWM=%d, RUN_TIME=%lums\n",
                ELEVATOR_IN1, ELEVATOR_IN2, ELEVATOR_SPEED, ELEVATOR_RUN_TIME_MS);
  setElevatorMotor(0);
}

// ==================== 虛擬位置更新 ====================

static long elevAbs(long v) { return (v < 0) ? -v : v; }

static void updateElevPosition() {
  unsigned long now = millis();

  if (elevState == ELEV_STOP) {
    elevStartPosMs = elevPosMs;
    elevTargetPosMs = elevPosMs;
    return;
  }

  if (elevSource == ELEV_SOURCE_WEB) {
    long elapsed = (long)(now - elevMoveStartMs);
    if (elapsed < 0) elapsed = 0;

    long total = elevAbs(elevTargetPosMs - elevStartPosMs);

    if (elapsed >= total) {
      elevPosMs = elevTargetPosMs;
    } else {
      if (elevTargetPosMs >= elevStartPosMs) {
        elevPosMs = elevStartPosMs + elapsed;
      } else {
        elevPosMs = elevStartPosMs - elapsed;
      }
    }

    if (elevPosMs < 0) elevPosMs = 0;
    if (elevPosMs > (long)ELEVATOR_RUN_TIME_MS) elevPosMs = (long)ELEVATOR_RUN_TIME_MS;
  } else if (elevSource == ELEV_SOURCE_PS4) {
    if (elevManualSpeedMag <= 0) elevManualSpeedMag = 1;

    long elapsed = (long)(now - elevManualStartMs);
    elevManualStartMs = now;

    long divisor = (ELEVATOR_SPEED > 0) ? (long)ELEVATOR_SPEED : 1;

    // 先累積殘差再取整：高頻主迴圈下 elapsed 常為 0，
    // 若每輪直接整除，低速位移會被截斷成 0（虛擬位置停滯、軟限位失準）。
    long acc = elevManualAcc + elapsed * elevManualSpeedMag;
    long dist = acc / divisor;
    elevManualAcc = acc - dist * divisor;

    long newPos = elevPosMs + ((elevManualSign >= 0) ? dist : -dist);

    if (newPos < 0) newPos = 0;
    if (newPos > (long)ELEVATOR_RUN_TIME_MS) newPos = (long)ELEVATOR_RUN_TIME_MS;

    elevPosMs = newPos;
  }
}

// ==================== 方向切換保護 ====================

static void prepareDirection(ElevatorState newState) {
  if (elevState != ELEV_STOP && elevState != newState) {
    updateElevPosition();
    setElevatorMotor(0);
  }
}

// ==================== 內部：依虛擬位置移動到指定層 ====================

static int nearestLevel(long pos) {
  int best = 0;
  long bestDiff = elevAbs(pos - (long)ELEV_LEVEL_POS_MS[0]);
  for (int i = 1; i < 2; i++) {
    long d = elevAbs(pos - (long)ELEV_LEVEL_POS_MS[i]);
    if (d < bestDiff) {
      bestDiff = d;
      best = i;
    }
  }
  return best;
}

static void beginMoveToPosition(long targetPos) {
  updateElevPosition();

  if (targetPos < 0) targetPos = 0;
  if (targetPos > (long)ELEVATOR_RUN_TIME_MS) targetPos = (long)ELEVATOR_RUN_TIME_MS;

  long diff = targetPos - elevPosMs;

  Serial.printf("[ELEV] Web 指令：目標=%ldms 目前=%ldms 差=%ldms\n",
                targetPos, elevPosMs, diff);

  if (elevAbs(diff) < 25) {
    // 到位判定：差距 <25ms 視為已到位，不輸出 PWM。
    // 注意開機時虛擬位置一律重置為 0（地板），
    // 若電梯實體停在塔頂，按「地板」會走這條路 → 馬達完全不動。
    Serial.printf("[ELEV] 差距 %ldms < 25ms → 判定已到位，不啟動馬達（虛擬位置可能與實體不同步）\n", diff);
    setElevatorMotor(0);
    elevState = ELEV_STOP;
    elevSource = ELEV_SOURCE_NONE;
    elevAutoStop = false;
    elevManualSpeedMag = 0;
    elevManualAcc = 0;
    elevPosMs = targetPos;
    elevStartPosMs = elevPosMs;
    elevTargetPosMs = elevPosMs;
    elevMoveStartMs = millis();
    return;
  }

  ElevatorState newState = (diff > 0) ? ELEV_UP : ELEV_DOWN;
  prepareDirection(newState);

  elevState = newState;
  elevSource = ELEV_SOURCE_WEB;
  elevAutoStop = true;
  elevStartPosMs = elevPosMs;
  elevTargetPosMs = targetPos;
  unsigned long now = millis();
  elevMoveStartMs = now;
  unsigned long dur = (unsigned long)elevAbs(diff);
  elevEndTime = now + dur;

  Serial.printf("[ELEV] 啟動 %s → %ldms，約 %lums 後自動停止\n",
                (diff > 0) ? "上升" : "下降", targetPos, dur);

  if (diff > 0) {
    setElevatorMotor(ELEVATOR_SPEED);
  } else {
    setElevatorMotor(-ELEVATOR_SPEED);
  }
}

static void beginMoveToLevel(int level) {
  if (level < 0) level = 0;
  if (level > 1) level = 1;
  beginMoveToPosition((long)ELEV_LEVEL_POS_MS[level]);
}

// ==================== Web 觸發：兩層高度 ====================

void elevatorTopWeb() {
  beginMoveToLevel(1);  // 高樼（塔頂）
}

void elevatorLadderWeb() {
  beginMoveToLevel(1);
}

void elevatorFloorWeb() {
  beginMoveToLevel(0);
}

void elevatorToTopWeb() { elevatorTopWeb(); }
void elevatorToLadderWeb() { elevatorLadderWeb(); }
void elevatorToFloorWeb() { elevatorFloorWeb(); }
void elevatorTowerTopWeb() { elevatorTopWeb(); }
void elevatorTowerWeb() { elevatorTopWeb(); }
void elevatorMiddleWeb() { elevatorLadderWeb(); }
void elevatorBottomWeb() { elevatorFloorWeb(); }

// ==================== 舊版 Web 上升 / 下降 ====================

void elevatorUpWeb() {
  updateElevPosition();
  int lvl = nearestLevel(elevPosMs);
  if (lvl < 1) lvl++;
  beginMoveToLevel(lvl);
}

void elevatorDownWeb() {
  updateElevPosition();
  int lvl = nearestLevel(elevPosMs);
  if (lvl > 0) lvl--;
  beginMoveToLevel(lvl);
}

// ==================== PS4 觸發 ====================

// 軟限位警告去重：同一個方向撞限位只印一次，離開後才允許再印
static bool elevLimitWarnedUp = false;
static bool elevLimitWarnedDown = false;

void elevatorSetUp(int speed) {
  updateElevPosition();

  if (elevPosMs >= (long)ELEVATOR_RUN_TIME_MS) {
    if (!elevLimitWarnedUp) {
      elevLimitWarnedUp = true;
      Serial.println("[ELEV] 虛擬位置已達塔頂（2000ms）→ 忽略上升指令，馬達不輸出");
    }
    elevPosMs = (long)ELEVATOR_RUN_TIME_MS;
    setElevatorMotor(0);
    elevState = ELEV_STOP;
    elevSource = ELEV_SOURCE_NONE;
    elevAutoStop = false;
    elevManualSpeedMag = 0;
    elevManualAcc = 0;
    return;
  }
  elevLimitWarnedUp = false;

  int mag = constrain(speed, 0, MOTOR_PWM_MAX);
  if (mag < 1) mag = 1;

  // 只在方向/來源切換時停機並重置積分基準；
  // 持續同向運轉時不重置，讓虛擬位置連續積分（避免截斷與速度斷續）。
  if (elevState != ELEV_UP || elevSource != ELEV_SOURCE_PS4) {
    updateElevPosition();
    setElevatorMotor(0);
    elevManualStartMs = millis();
    elevManualAcc = 0;
    Serial.printf("[ELEV] PS4 啟動上升（PWM=%d），目前虛擬位置=%ldms\n", mag, elevPosMs);
  }

  elevState = ELEV_UP;
  elevSource = ELEV_SOURCE_PS4;
  elevAutoStop = false;
  elevManualSign = 1;
  elevManualSpeedMag = mag;

  elevEndTime = 0;

  setElevatorMotor(mag);
}

void elevatorSetDown(int speed) {
  updateElevPosition();

  if (elevPosMs <= 0) {
    if (!elevLimitWarnedDown) {
      elevLimitWarnedDown = true;
      Serial.println("[ELEV] 虛擬位置已達地板（0ms）→ 忽略下降指令，馬達不輸出");
    }
    elevPosMs = 0;
    setElevatorMotor(0);
    elevState = ELEV_STOP;
    elevSource = ELEV_SOURCE_NONE;
    elevAutoStop = false;
    elevManualSpeedMag = 0;
    elevManualAcc = 0;
    return;
  }
  elevLimitWarnedDown = false;

  int mag = constrain(speed, 0, MOTOR_PWM_MAX);
  if (mag < 1) mag = 1;

  // 只在方向/來源切換時停機並重置積分基準（同 elevatorSetUp）
  if (elevState != ELEV_DOWN || elevSource != ELEV_SOURCE_PS4) {
    updateElevPosition();
    setElevatorMotor(0);
    elevManualStartMs = millis();
    elevManualAcc = 0;
    Serial.printf("[ELEV] PS4 啟動下降（PWM=%d），目前虛擬位置=%ldms\n", mag, elevPosMs);
  }

  elevState = ELEV_DOWN;
  elevSource = ELEV_SOURCE_PS4;
  elevAutoStop = false;
  elevManualSign = -1;
  elevManualSpeedMag = mag;

  elevEndTime = 0;

  setElevatorMotor(-mag);
}

// ==================== 強制停止 ====================

void elevatorStop() {
  updateElevPosition();

  // 只在「原本有在動」時列印，避免重複停止指令造成噪音
  if (elevState != ELEV_STOP) {
    Serial.printf("[ELEV] 停止（原狀態=%s，來源=%d），虛擬位置=%ldms\n",
                  (elevState == ELEV_UP) ? "上升" : "下降",
                  (int)elevSource, elevPosMs);
  }

  setElevatorMotor(0);

  elevState = ELEV_STOP;
  elevSource = ELEV_SOURCE_NONE;
  elevAutoStop = false;
  elevManualSpeedMag = 0;
  elevManualSign = 0;
  elevManualAcc = 0;

  elevStartPosMs = elevPosMs;
  elevTargetPosMs = elevPosMs;
  elevMoveStartMs = millis();
  elevEndTime = 0;
}

// ==================== 定時檢查 ====================

void updateElevator() {
  updateElevPosition();

  if (elevSource == ELEV_SOURCE_PS4 && elevState != ELEV_STOP) {
    if ((elevState == ELEV_UP && elevPosMs >= (long)ELEVATOR_RUN_TIME_MS) ||
        (elevState == ELEV_DOWN && elevPosMs <= 0)) {
      Serial.printf("[ELEV] PS4 撞到軟限位（%s）→ 自動停止\n",
                    (elevState == ELEV_UP) ? "塔頂" : "地板");
      elevPosMs = (elevState == ELEV_UP) ? (long)ELEVATOR_RUN_TIME_MS : 0L;
      setElevatorMotor(0);
      elevState = ELEV_STOP;
      elevSource = ELEV_SOURCE_NONE;
      elevManualSpeedMag = 0;
      elevManualSign = 0;
      elevManualAcc = 0;
      elevEndTime = 0;
      elevStartPosMs = elevPosMs;
      elevTargetPosMs = elevPosMs;
      return;
    }
  }

  if (elevSource == ELEV_SOURCE_WEB && elevAutoStop &&
      elevState != ELEV_STOP) {
    if ((long)(millis() - elevEndTime) >= 0) {
      elevPosMs = elevTargetPosMs;
      Serial.printf("[ELEV] 抵達目標 %ldms，自動停止\n", elevPosMs);
      elevatorStop();
    }
  }
}

// ==================== 狀態查詢 ====================

int getElevatorSource() {
  return (int)elevSource;
}