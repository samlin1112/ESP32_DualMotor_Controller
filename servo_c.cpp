#include <Arduino.h>

#include "config.h"
#include "servo_c.h"
#include <ESP32Servo.h>

// ==================== 伺服馬達 C（左右移動）狀態 ====================

static Servo servoC;
static bool servoCAttached = false;

static int servoCSource = 0;                            // 0=NONE, 1=WEB, 2=PS4
static int servoCAngle = SERVO_C_LEFT_ANGLE;            // 目前角度（開機為左側角度）

// ==================== 初始化 ====================

void initServoC() {
  servoC.attach(SERVO_C_PIN);

  servoCAttached = servoC.attached();
  servoCAngle = constrain(SERVO_C_LEFT_ANGLE, 0, 180);

  // 未 attach 成功時不寫角度（Servo::write 內部亦會檢查，雙重保險）
  if (servoCAttached) {
    servoC.write(servoCAngle);
  }

  servoCSource = 0;

  Serial.printf("Servo C initialized (pin=%d, start angle=%d).\n",
                SERVO_C_PIN, servoCAngle);
}

// ==================== 左右移動 ====================

void servoMoveLeft(int source) {
  if (!servoCAttached) return;

  int targetAngle = constrain(SERVO_C_LEFT_ANGLE, 0, 180);
  servoC.write(targetAngle);

  servoCAngle = targetAngle;
  servoCSource = source;

  Serial.printf("Servo C moved LEFT (source=%d), angle=%d\n",
                source, targetAngle);
}

void servoMoveRight(int source) {
  if (!servoCAttached) return;

  int targetAngle = constrain(SERVO_C_RIGHT_ANGLE, 0, 180);
  servoC.write(targetAngle);

  servoCAngle = targetAngle;
  servoCSource = source;

  Serial.printf("Servo C moved RIGHT (source=%d), angle=%d\n",
                source, targetAngle);
}

// ==================== 狀態查詢 ====================

int getServoCSource() {
  return servoCSource;
}

int getServoCAngle() {
  return servoCAngle;
}
