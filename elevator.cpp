#include <Arduino.h>

#include "config.h"
#include "motor.h"
#include "elevator.h"

// ==================== 電梯狀態 ====================
// 直接控制：按住上升就上升、按住下降就下降，放開即停止。
// 沒有虛擬位置、沒有軟限位、沒有自動定位，行為與車輪馬達一致。

enum ElevatorSource {
  ELEV_SOURCE_NONE,
  ELEV_SOURCE_WEB,
  ELEV_SOURCE_PS4
};

static int elevSpeed = 0;  // 目前 PWM 輸出：-255..255（0 = 停止）
static ElevatorSource elevSource = ELEV_SOURCE_NONE;

// Web「電梯維持」閂鎖：slow 上升中，放開按鈕也不停止，
// 直到按下「地板」下降（elevatorWebHoldDown）或任何停止（elevatorStop）解除。
static bool elevHoldLatch = false;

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

  elevSpeed = 0;
  elevSource = ELEV_SOURCE_NONE;
  elevHoldLatch = false;

  elevLoggedSpeed = -1000;   // 強制第一筆輸出一定會列印（開機自檢）
  elevLogMs = 0;

  Serial.printf("[ELEV] Elevator initialized. GPIO%d/GPIO%d, PWM=%d（直接控制，無虛擬位置）\n",
                ELEVATOR_IN1, ELEVATOR_IN2, ELEVATOR_SPEED);
  setElevatorMotor(0);
}

// ==================== 直接控制（PS4 右搖桿 / Web 按住） ====================

// 呼叫即依方向輸出 PWM 並持續運轉，直到 elevatorStop()／
// 搖桿回死區／網頁放開按鈕為止。沒有虛擬位置與軟限位。
static void setElevatorManual(int speed, int sign, ElevatorSource source) {
  int mag = constrain(speed, 0, MOTOR_PWM_MAX);
  if (mag < 1) mag = 1;

  int output = (sign > 0) ? mag : -mag;

  // 只在方向/來源/幅度改變時列印，避免右搖桿每圈呼叫造成刷屏
  if (elevSpeed != output || elevSource != source) {
    Serial.printf("[ELEV] %s %s（PWM=%d）\n",
                  (source == ELEV_SOURCE_WEB) ? "Web 按住" : "PS4 右搖桿",
                  (sign > 0) ? "上升" : "下降", mag);
  }

  elevSpeed = output;
  elevSource = source;
  setElevatorMotor(output);
}

void elevatorSetUp(int speed) {
  setElevatorManual(speed, 1, ELEV_SOURCE_PS4);
}

void elevatorSetDown(int speed) {
  setElevatorManual(speed, -1, ELEV_SOURCE_PS4);
}

void elevatorWebHoldUp() {
  setElevatorManual(ELEVATOR_SPEED, 1, ELEV_SOURCE_WEB);
}

// 解除「電梯維持」閂鎖；只有在真的處於閂鎖狀態時才列印，避免一般停止刷屏。
static void releaseElevHoldLatch(const char* reason) {
  if (elevHoldLatch) {
    elevHoldLatch = false;
    Serial.printf("[ELEV] 電梯維持解除（%s）\n", reason);
  }
}

void elevatorWebHoldDown() {
  releaseElevHoldLatch("地板下降");   // 按下「地板」下降即解除「電梯維持」閂鎖
  setElevatorManual(ELEVATOR_SPEED, -1, ELEV_SOURCE_WEB);
}

// Web「電梯維持」：閂鎖慢速上升。呼叫一次即持續運轉，放開按鈕也不停，
// 直到 elevatorWebHoldDown() 或 elevatorStop() 解除閂鎖。
// 來源仍為 WEB(1)，故已連線且位於死區的 PS4 右搖桿不會誤停，
// 而 PS4 右搖桿有操作時仍能照既有 arbitration 接管。
void elevatorWebHoldLatch() {
  if (!elevHoldLatch) {
    Serial.println("[ELEV] 電梯維持：閂鎖慢速上升（按地板下降或停止解除）");
  }
  elevHoldLatch = true;
  setElevatorManual(ELEVATOR_HOLD_SPEED, 1, ELEV_SOURCE_WEB);
}

// ==================== 強制停止 ====================

void elevatorStop() {
  releaseElevHoldLatch("停止");   // 任何明確停止都解除「電梯維持」閂鎖

  if (elevSpeed != 0) {
    Serial.printf("[ELEV] 停止（原輸出=%d，來源=%d）\n",
                  elevSpeed, (int)elevSource);
  }

  elevSpeed = 0;
  elevSource = ELEV_SOURCE_NONE;
  setElevatorMotor(0);
}

// ==================== 定時檢查 ====================
// 直接控制模式下不需定時任務（無虛擬位置、無自動停車）。
// 保留此 API 供 controller.cpp 既有呼叫，避免更動其他模組。

void updateElevator() {
}

// ==================== 狀態查詢 ====================

int getElevatorSource() {
  return (int)elevSource;
}
