#include <Arduino.h>

#include "config.h"
#include "servo_c.h"
#include <ESP32Servo.h>

// ==================== 伺服馬達 C（左右移動）狀態 ====================

static Servo servoC;
static bool servoCAttached = false;

static int servoCSource = 0;                            // 0=NONE, 1=WEB, 2=PS4
static int servoCAngle = SERVO_C_LEFT_ANGLE;            // 目前角度（開機為左側角度）

// ==================== 自我測試序列 ====================
// 順序：中位 90° → 左 → 右 → 中位 90°，每步停留 SERVO_C_TEST_STEP_MS 後自動結束。
// 用途：90° 為多數機構都能到達的位置，若「中位會動、左右不動」表示角度超出機構行程；
//       若完全不動則為訊號未輸出或供電問題（配合序列埠輸出判讀）。
static const int SERVO_C_TEST_STEPS[] = {
  90,
  SERVO_C_LEFT_ANGLE,
  SERVO_C_RIGHT_ANGLE,
  90
};
static const int SERVO_C_TEST_STEP_COUNT =
    sizeof(SERVO_C_TEST_STEPS) / sizeof(SERVO_C_TEST_STEPS[0]);
static const unsigned long SERVO_C_TEST_STEP_MS = 1500;

static bool servoCTestRunning = false;
static int servoCTestIndex = -1;
static unsigned long servoCTestNextAt = 0;

// ==================== 內部：寫入角度 ====================

static void servoCWrite(int angle, int source) {
  int targetAngle = constrain(angle, 0, 180);
  servoC.write(targetAngle);

  servoCAngle = targetAngle;
  servoCSource = source;
}

// ==================== 初始化 ====================

void initServoC() {
  // 明確指定 50Hz 與 1000~2000us pulse；不要用 ESP32Servo 預設的 544~2400us，
  // 否則角度端點會把舵盤推向機械終點，造成「有聲音但不轉」的堵轉。
  servoC.setPeriodHertz(50);
  servoC.attach(SERVO_C_PIN, SERVO_C_MIN_PULSE_US, SERVO_C_MAX_PULSE_US);

  servoCAttached = servoC.attached();
  servoCAngle = constrain(SERVO_C_LEFT_ANGLE, 0, 180);

  // 未 attach 成功時不寫角度（Servo::write 內部亦會檢查，雙重保險）
  if (servoCAttached) {
    servoC.write(servoCAngle);
  }

  servoCSource = 0;
  servoCTestRunning = false;
  servoCTestIndex = -1;
  servoCTestNextAt = 0;

  if (servoCAttached) {
    Serial.printf("Servo C initialized (pin=%d, pulse=%d..%dus, start angle=%d).\n",
                  SERVO_C_PIN, SERVO_C_MIN_PULSE_US, SERVO_C_MAX_PULSE_US,
                  servoCAngle);
  } else {
    Serial.printf("[Servo C] attach FAILED (pin=%d): pin will not output PWM. "
                  "Check SERVO_C_PIN conflicts in config.h.\n", SERVO_C_PIN);
  }
}

// ==================== 左右移動 ====================

void servoMoveLeft(int source) {
  if (!servoCAttached) return;

  servoCWrite(SERVO_C_LEFT_ANGLE, source);
  servoCTestRunning = false;   // 手動指令優先，取消進行中的自我測試

  Serial.printf("Servo C moved LEFT (source=%d), angle=%d\n",
                source, servoCAngle);
}

void servoMoveRight(int source) {
  if (!servoCAttached) return;

  servoCWrite(SERVO_C_RIGHT_ANGLE, source);
  servoCTestRunning = false;   // 手動指令優先，取消進行中的自我測試

  Serial.printf("Servo C moved RIGHT (source=%d), angle=%d\n",
                source, servoCAngle);
}

// ==================== 自我測試（非阻塞） ====================

void servoCTest(int source) {
  if (!servoCAttached) {
    Serial.println("Servo C test skipped (servo not attached).");
    return;
  }

  servoCTestRunning = true;
  servoCTestIndex = 0;

  servoCWrite(SERVO_C_TEST_STEPS[0], source);
  servoCTestNextAt = millis() + SERVO_C_TEST_STEP_MS;

  Serial.printf("Servo C self-test started (step 1/%d, angle=%d).\n",
                SERVO_C_TEST_STEP_COUNT, servoCAngle);
}

bool isServoCTesting() {
  return servoCTestRunning;
}

void updateServoC() {
  if (!servoCTestRunning) return;
  if ((long)(millis() - servoCTestNextAt) < 0) return;

  servoCTestIndex++;
  if (servoCTestIndex >= SERVO_C_TEST_STEP_COUNT) {
    servoCTestRunning = false;
    servoCTestIndex = -1;
    Serial.println("Servo C self-test finished.");
    return;
  }

  servoCWrite(SERVO_C_TEST_STEPS[servoCTestIndex], servoCSource);
  servoCTestNextAt = millis() + SERVO_C_TEST_STEP_MS;

  Serial.printf("Servo C self-test step %d/%d, angle=%d\n",
                servoCTestIndex + 1, SERVO_C_TEST_STEP_COUNT, servoCAngle);
}

// ==================== 狀態查詢 ====================

int getServoCSource() {
  return servoCSource;
}

int getServoCAngle() {
  return servoCAngle;
}
