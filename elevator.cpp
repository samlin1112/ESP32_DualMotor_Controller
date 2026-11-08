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

static ElevatorState elevState = ELEV_STOP;
static ElevatorSource elevSource = ELEV_SOURCE_NONE;
static bool elevAutoStop = false;
static unsigned long elevEndTime = 0;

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

  Serial.println("Elevator initialized.");
}

// ==================== 方向切換保護 ====================

static void prepareDirection(ElevatorState newState) {
  if (elevState != ELEV_STOP && elevState != newState) {
    // 先停止，再切換方向
    setElevatorMotor(0);
  }
}

// ==================== Web 觸發 ====================

void elevatorUpWeb() {
  prepareDirection(ELEV_UP);

  elevState = ELEV_UP;
  elevSource = ELEV_SOURCE_WEB;
  elevAutoStop = true;
  elevEndTime = millis() + ELEVATOR_RUN_TIME_MS;

  setElevatorMotor(ELEVATOR_SPEED);
}

void elevatorDownWeb() {
  prepareDirection(ELEV_DOWN);

  elevState = ELEV_DOWN;
  elevSource = ELEV_SOURCE_WEB;
  elevAutoStop = true;
  elevEndTime = millis() + ELEVATOR_RUN_TIME_MS;

  setElevatorMotor(-ELEVATOR_SPEED);
}

// ==================== PS4 觸發 ====================

void elevatorSetUp(int speed) {
  prepareDirection(ELEV_UP);

  elevState = ELEV_UP;
  elevSource = ELEV_SOURCE_PS4;
  elevAutoStop = false;
  elevEndTime = 0;

  setElevatorMotor(constrain(speed, 0, MOTOR_PWM_MAX));
}

void elevatorSetDown(int speed) {
  prepareDirection(ELEV_DOWN);

  elevState = ELEV_DOWN;
  elevSource = ELEV_SOURCE_PS4;
  elevAutoStop = false;
  elevEndTime = 0;

  setElevatorMotor(-constrain(speed, 0, MOTOR_PWM_MAX));
}

// ==================== 強制停止 ====================

void elevatorStop() {
  setElevatorMotor(0);

  elevState = ELEV_STOP;
  elevSource = ELEV_SOURCE_NONE;
  elevAutoStop = false;
  elevEndTime = 0;
}

// ==================== 定時檢查 ====================

void updateElevator() {
  if (elevSource == ELEV_SOURCE_WEB && elevAutoStop &&
      elevState != ELEV_STOP) {
    if ((long)(millis() - elevEndTime) >= 0) {
      elevatorStop();
    }
  }
}

// ==================== 狀態查詢 ====================

int getElevatorSource() {
  return (int)elevSource;
}
