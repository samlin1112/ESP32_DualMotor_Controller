#include <Arduino.h>

#include "config.h"
#include "servo.h"
#include <ESP32Servo.h>

// ==================== 伺服馬達 A 狀態 ====================

enum ServoState {
  SERVO_IDLE,
  SERVO_ROTATED
};

static Servo servoA;
static bool servoAttached = false;

static ServoState servoState = SERVO_IDLE;
static int servoSource = 0;                 // 0=NONE, 1=WEB, 2=PS4
static unsigned long servoRecoverAt = 0;   // 恢復原位的時間

// ==================== 初始化 ====================

void initServo() {
  servoA.attach(SERVO_A_PIN);
  servoA.write(SERVO_A_HOME_ANGLE);

  servoAttached = servoA.attached();
  servoState = SERVO_IDLE;
  servoSource = 0;
  servoRecoverAt = 0;

  Serial.println("Servo A initialized.");
}

// ==================== 觸發旋轉 ====================

void triggerServoA(int source) {
  if (!servoAttached) return;

  int targetAngle = SERVO_A_HOME_ANGLE + SERVO_A_ROTATE_ANGLE;
  targetAngle = constrain(targetAngle, 0, 180);

  // 先旋轉到目標角度，之後由 updateServo() 負責恢復
  servoA.write(targetAngle);

  servoState = SERVO_ROTATED;
  servoSource = source;
  servoRecoverAt = millis() + SERVO_A_HOLD_TIME_MS;

  Serial.printf("Servo A triggered (source=%d), angle=%d\n", source, targetAngle);
}

// ==================== 定時恢復 ====================

void updateServo() {
  if (!servoAttached) return;

  if (servoState == SERVO_ROTATED &&
      (long)(millis() - servoRecoverAt) >= 0) {
    servoA.write(SERVO_A_HOME_ANGLE);

    servoState = SERVO_IDLE;
    servoSource = 0;
    servoRecoverAt = 0;

    Serial.println("Servo A recovered.");
  }
}

// ==================== 狀態查詢 ====================

int getServoSource() {
  return servoSource;
}

bool isServoABusy() {
  return servoState == SERVO_ROTATED;
}