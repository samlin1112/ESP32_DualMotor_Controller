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

static const unsigned long ELEV_LEVEL_POS_MS[3] = {
  0UL,
  ELEVATOR_LADDER_TIME_MS,
  ELEVATOR_RUN_TIME_MS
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
static long elevManualStartPos = 0;
static int elevManualSign = 0;
static int elevManualSpeedMag = 0;

static void setElevatorMotor(int speed) {
  setMotor(ELEVATOR_IN1, ELEVATOR_IN2, speed);
}

// ==================== 初始化 ====================

void initElevator() {
  pinMode(ELEVATOR_IN1, OUTPUT);
  pinMode(ELEVATOR_IN2, OUTPUT);
  setElevatorMotor(0);

  elevState = ELEV_STOP;
  elevSource = ELEV_SOURCE_NONE;
  elevAutoStop = false;
  elevEndTime = 0;

  elevPosMs = 0;
  elevStartPosMs = 0;
  elevTargetPosMs = 0;
  elevMoveStartMs = 0;
  elevManualStartMs = 0;
  elevManualStartPos = 0;
  elevManualSign = 0;
  elevManualSpeedMag = 0;

  Serial.println("Elevator initialized.");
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
    if (elapsed < 0) elapsed = 0;

    long divisor = (ELEVATOR_SPEED > 0) ? (long)ELEVATOR_SPEED : 1;
    long dist = (long)elapsed * elevManualSpeedMag / divisor;

    if (elevManualSign >= 0) {
      elevPosMs = elevManualStartPos + dist;
    } else {
      elevPosMs = elevManualStartPos - dist;
    }

    if (elevPosMs < 0) elevPosMs = 0;
    if (elevPosMs > (long)ELEVATOR_RUN_TIME_MS) elevPosMs = (long)ELEVATOR_RUN_TIME_MS;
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
  for (int i = 1; i < 3; i++) {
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
  if (elevAbs(diff) < 25) {
    setElevatorMotor(0);
    elevState = ELEV_STOP;
    elevSource = ELEV_SOURCE_NONE;
    elevAutoStop = false;
    elevManualSpeedMag = 0;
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

  if (diff > 0) {
    setElevatorMotor(ELEVATOR_SPEED);
  } else {
    setElevatorMotor(-ELEVATOR_SPEED);
  }
}

static void beginMoveToLevel(int level) {
  if (level < 0) level = 0;
  if (level > 2) level = 2;
  beginMoveToPosition((long)ELEV_LEVEL_POS_MS[level]);
}

// ==================== Web 觸發：三層高度 ====================

void elevatorTopWeb() {
  beginMoveToLevel(2);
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
  if (lvl < 2) lvl++;
  beginMoveToLevel(lvl);
}

void elevatorDownWeb() {
  updateElevPosition();
  int lvl = nearestLevel(elevPosMs);
  if (lvl > 0) lvl--;
  beginMoveToLevel(lvl);
}

// ==================== PS4 觸發 ====================

void elevatorSetUp(int speed) {
  updateElevPosition();

  if (elevPosMs >= (long)ELEVATOR_RUN_TIME_MS) {
    elevPosMs = (long)ELEVATOR_RUN_TIME_MS;
    setElevatorMotor(0);
    elevState = ELEV_STOP;
    elevSource = ELEV_SOURCE_NONE;
    elevAutoStop = false;
    elevManualSpeedMag = 0;
    return;
  }

  int mag = constrain(speed, 0, MOTOR_PWM_MAX);
  if (mag < 1) mag = 1;

  if (elevState != ELEV_STOP && elevState != ELEV_UP) {
    updateElevPosition();
    setElevatorMotor(0);
  }

  elevState = ELEV_UP;
  elevSource = ELEV_SOURCE_PS4;
  elevAutoStop = false;
  elevManualStartPos = elevPosMs;
  elevManualStartMs = millis();
  elevManualSign = 1;
  elevManualSpeedMag = mag;

  elevEndTime = 0;

  setElevatorMotor(mag);
}

void elevatorSetDown(int speed) {
  updateElevPosition();

  if (elevPosMs <= 0) {
    elevPosMs = 0;
    setElevatorMotor(0);
    elevState = ELEV_STOP;
    elevSource = ELEV_SOURCE_NONE;
    elevAutoStop = false;
    elevManualSpeedMag = 0;
    return;
  }

  int mag = constrain(speed, 0, MOTOR_PWM_MAX);
  if (mag < 1) mag = 1;

  if (elevState != ELEV_STOP && elevState != ELEV_DOWN) {
    updateElevPosition();
    setElevatorMotor(0);
  }

  elevState = ELEV_DOWN;
  elevSource = ELEV_SOURCE_PS4;
  elevAutoStop = false;
  elevManualStartPos = elevPosMs;
  elevManualStartMs = millis();
  elevManualSign = -1;
  elevManualSpeedMag = mag;

  elevEndTime = 0;

  setElevatorMotor(-mag);
}

// ==================== 強制停止 ====================

void elevatorStop() {
  updateElevPosition();

  setElevatorMotor(0);

  elevState = ELEV_STOP;
  elevSource = ELEV_SOURCE_NONE;
  elevAutoStop = false;
  elevManualSpeedMag = 0;
  elevManualSign = 0;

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
      elevPosMs = (elevState == ELEV_UP) ? (long)ELEVATOR_RUN_TIME_MS : 0L;
      setElevatorMotor(0);
      elevState = ELEV_STOP;
      elevSource = ELEV_SOURCE_NONE;
      elevManualSpeedMag = 0;
      elevManualSign = 0;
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
      elevatorStop();
    }
  }
}

// ==================== 狀態查詢 ====================

int getElevatorSource() {
  return (int)elevSource;
}