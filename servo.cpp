#include <Arduino.h>

#include "config.h"
#include "servo.h"
#include <ESP32Servo.h>

// ==================== 伺服馬達 A 狀態 ====================

enum ServoAState {
  SERVO_A_IDLE,       // 停留在 0°（開機或旋轉序列結束）
  SERVO_A_HOLD_90,    // 強制固定在 90°，不自動復原
  SERVO_A_ROTATING    // 正在執行 0° → 130° → 0° 序列
};

// 旋轉序列步驟：
//   0：已寫入 0°，等待 SERVO_A_HOLD_TIME_MS
//   1：寫入 130°，等待 SERVO_A_HOLD_TIME_MS
//   2：寫入 0°，序列結束並回到 IDLE
enum {
  SERVO_A_STEP_FIRST = 0,
  SERVO_A_STEP_PEAK  = 1,
  SERVO_A_STEP_LAST  = 2
};

static Servo servoA;
static bool servoAttached = false;

static ServoAState servoState = SERVO_A_IDLE;
static int servoSource = 0;                       // 0=NONE, 1=WEB, 2=PS4
static int servoStep = SERVO_A_STEP_FIRST;
static unsigned long servoNextStepAt = 0;         // 下一步的執行時刻

// ==================== 初始化 ====================

void initServo() {
  servoA.attach(SERVO_A_PIN);
  servoA.write(SERVO_A_HOME_ANGLE);

  servoAttached = servoA.attached();
  servoState = SERVO_A_IDLE;
  servoSource = 0;
  servoStep = SERVO_A_STEP_FIRST;
  servoNextStepAt = 0;

  Serial.println("Servo A initialized.");
}

// ==================== 內部：寫入角度 ====================

static void servoAWriteAngle(int angle) {
  servoA.write(constrain(angle, 0, 180));
}

// ==================== 旋轉序列：0° → 130° → 0° ====================

void triggerServoA(int source) {
  if (!servoAttached) return;

  // 無條件重新開始：不論目前固定在 90° 或序列進行中，先回到 0°，
  // 再交給 updateServo() 非阻塞地推進後續兩步。
  servoState = SERVO_A_ROTATING;
  servoSource = source;
  servoStep = SERVO_A_STEP_FIRST;

  servoAWriteAngle(SERVO_A_HOME_ANGLE);
  servoNextStepAt = millis() + SERVO_A_HOLD_TIME_MS;

  Serial.printf("Servo A rotate started (source=%d): %d° → %d° → %d°, step=%lums\n",
                source,
                SERVO_A_HOME_ANGLE,
                constrain(SERVO_A_HOME_ANGLE + SERVO_A_ROTATE_ANGLE, 0, 180),
                SERVO_A_HOME_ANGLE,
                SERVO_A_HOLD_TIME_MS);
}

// ==================== 強制固定在 90° ====================

void forceServoA90(int source) {
  if (!servoAttached) return;

  // 直接覆寫狀態與角度；正在進行的旋轉序列會被放棄
  //（updateServo() 只在 ROTATING 狀態推進）。固定在 90° 直到下一次指令。
  servoState = SERVO_A_HOLD_90;
  servoSource = source;

  int targetAngle = constrain(SERVO_A_FORCE_ANGLE, 0, 180);
  servoAWriteAngle(targetAngle);

  Serial.printf("Servo A forced to %d° (source=%d), holding.\n", targetAngle, source);
}

// ==================== 非阻塞序列推進 ====================

void updateServo() {
  if (!servoAttached) return;
  if (servoState != SERVO_A_ROTATING) return;
  if ((long)(millis() - servoNextStepAt) < 0) return;

  servoStep++;
  switch (servoStep) {
    case SERVO_A_STEP_PEAK:
      servoAWriteAngle(SERVO_A_HOME_ANGLE + SERVO_A_ROTATE_ANGLE);
      servoNextStepAt = millis() + SERVO_A_HOLD_TIME_MS;
      Serial.printf("Servo A rotate step 2/3: angle=%d°\n",
                    constrain(SERVO_A_HOME_ANGLE + SERVO_A_ROTATE_ANGLE, 0, 180));
      break;

    case SERVO_A_STEP_LAST:
      servoAWriteAngle(SERVO_A_HOME_ANGLE);
      servoState = SERVO_A_IDLE;
      servoSource = 0;
      Serial.println("Servo A rotate finished, stays at 0°.");
      break;

    default:
      // 保險：異常步數直接回到安全狀態
      servoAWriteAngle(SERVO_A_HOME_ANGLE);
      servoState = SERVO_A_IDLE;
      servoSource = 0;
      break;
  }
}

// ==================== 狀態查詢 ====================

int getServoSource() {
  return servoSource;
}

bool isServoABusy() {
  return servoState == SERVO_A_ROTATING;
}
