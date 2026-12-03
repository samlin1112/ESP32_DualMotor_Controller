#include <Arduino.h>

#include "config.h"
#include "servo_c.h"
#include <ESP32Servo.h>

// ==================== 伺服馬達 C（左右移動）狀態 ====================

static Servo servoC;
static bool servoCAttached = false;

static int servoCSource = 0;                            // 0=NONE, 1=WEB, 2=PS4
static int servoCAngle = SERVO_C_LEFT_ANGLE;            // 目前角度（開機為左側角度）
static int servoCLastPulseUs = SERVO_C_LEFT_PULSE_US;   // 最後一次實際輸出的脉寬（診斷用）

// ==================== 角度 ↔ 脉寬轉換 ====================
// 角度是邏輯值；實際脉寬由 config.h 的 LEFT/RIGHT_PULSE_US 決定。
// 實測 1000~2000us 只走 90°，代表這顆伺服的完整行程需要更寬的脉寬跨度。

static inline int servoCAngleLo() {
  return (SERVO_C_LEFT_ANGLE < SERVO_C_RIGHT_ANGLE) ? SERVO_C_LEFT_ANGLE : SERVO_C_RIGHT_ANGLE;
}

static inline int servoCAngleHi() {
  return (SERVO_C_LEFT_ANGLE > SERVO_C_RIGHT_ANGLE) ? SERVO_C_LEFT_ANGLE : SERVO_C_RIGHT_ANGLE;
}

static int servoCAngleToPulse(int angle) {
  int a = constrain(angle, servoCAngleLo(), servoCAngleHi());
  long angleSpan = (long)SERVO_C_RIGHT_ANGLE - SERVO_C_LEFT_ANGLE;
  if (angleSpan == 0) return SERVO_C_LEFT_PULSE_US;

  long pulseSpan = (long)SERVO_C_RIGHT_PULSE_US - SERVO_C_LEFT_PULSE_US;
  return (int)(SERVO_C_LEFT_PULSE_US +
               (long)(a - SERVO_C_LEFT_ANGLE) * pulseSpan / angleSpan);
}

static int servoCPulseToAngle(int pulseUs) {
  long pulseSpan = (long)SERVO_C_RIGHT_PULSE_US - SERVO_C_LEFT_PULSE_US;
  if (pulseSpan == 0) return SERVO_C_LEFT_ANGLE;

  long angleSpan = (long)SERVO_C_RIGHT_ANGLE - SERVO_C_LEFT_ANGLE;
  long a = (long)(pulseUs - SERVO_C_LEFT_PULSE_US) * angleSpan / pulseSpan
           + SERVO_C_LEFT_ANGLE;
  return constrain((int)a, servoCAngleLo(), servoCAngleHi());
}

// ==================== 內部：寫入脉寬 / 角度 ====================

static void servoCWritePulse(int pulseUs) {
  int targetUs = constrain(pulseUs, SERVO_C_ATTACH_MIN_PULSE_US,
                           SERVO_C_ATTACH_MAX_PULSE_US);
  servoC.writeMicroseconds(targetUs);
  servoCLastPulseUs = targetUs;
}

static void servoCWrite(int angle, int source) {
  int targetAngle = constrain(angle, servoCAngleLo(), servoCAngleHi());
  servoCWritePulse(servoCAngleToPulse(targetAngle));

  servoCAngle = targetAngle;
  servoCSource = source;
}

// ==================== 自我測試序列 ====================
// 順序：中位 90° → 左 → 右 → 中位 90°，每步停留 1500 ms 後自動結束。
// 90° 會自動映射到兩個脉寬端點的中點（目前為 1500us）。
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

// ==================== 脉寬校准序列 ====================
// 依序輸出 SERVO_C_CAL_PULSES_US，用肉眼量出這顆伺服的實際行程後回填端點常數。
static const int SERVO_C_CAL_STEP_COUNT =
    sizeof(SERVO_C_CAL_PULSES_US) / sizeof(SERVO_C_CAL_PULSES_US[0]);

static bool servoCCalRunning = false;
static int servoCCalIndex = -1;
static unsigned long servoCCalNextAt = 0;

// ==================== 初始化 ====================

void initServoC() {
  // attach 範圍放寬到 library 允許的 500~2500us，避免 writeMicroseconds() 被 clamp。
  // 實際端點由 SERVO_C_LEFT_PULSE_US / RIGHT_PULSE_US 決定，不再用 write(angle) 的內建映射。
  servoC.setPeriodHertz(50);
  servoC.attach(SERVO_C_PIN, SERVO_C_ATTACH_MIN_PULSE_US, SERVO_C_ATTACH_MAX_PULSE_US);

  servoCAttached = servoC.attached();
  servoCAngle = constrain(SERVO_C_LEFT_ANGLE, servoCAngleLo(), servoCAngleHi());

  // 未 attach 成功時不寫角度（Servo::writeMicroseconds 內部亦會檢查，雙重保險）
  if (servoCAttached) {
    servoCWritePulse(servoCAngleToPulse(servoCAngle));
  }

  servoCSource = 0;
  servoCTestRunning = false;
  servoCTestIndex = -1;
  servoCTestNextAt = 0;
  servoCCalRunning = false;
  servoCCalIndex = -1;
  servoCCalNextAt = 0;

  if (servoCAttached) {
    Serial.printf("Servo C initialized (pin=%d, attach=%d..%dus, left=%dus, right=%dus, "
                  "start angle=%d, pulse=%dus).\n",
                  SERVO_C_PIN, SERVO_C_ATTACH_MIN_PULSE_US, SERVO_C_ATTACH_MAX_PULSE_US,
                  SERVO_C_LEFT_PULSE_US, SERVO_C_RIGHT_PULSE_US,
                  servoCAngle, servoCLastPulseUs);
  } else {
    Serial.printf("[Servo C] attach FAILED (pin=%d): pin will not output PWM. "
                  "Check SERVO_C_PIN conflicts in config.h.\n", SERVO_C_PIN);
  }
}

// ==================== 左右移動 ====================

void servoMoveLeft(int source) {
  if (!servoCAttached) return;

  servoCWrite(SERVO_C_LEFT_ANGLE, source);
  servoCTestRunning = false;   // 手動指令優先，取消進行中的序列
  servoCCalRunning = false;

  Serial.printf("Servo C moved LEFT (source=%d), angle=%d, pulse=%dus\n",
                source, servoCAngle, servoCLastPulseUs);
}

void servoMoveRight(int source) {
  if (!servoCAttached) return;

  servoCWrite(SERVO_C_RIGHT_ANGLE, source);
  servoCTestRunning = false;   // 手動指令優先，取消進行中的序列
  servoCCalRunning = false;

  Serial.printf("Servo C moved RIGHT (source=%d), angle=%d, pulse=%dus\n",
                source, servoCAngle, servoCLastPulseUs);
}

// ==================== 強制固定在 90° ====================

void forceServoC90(int source) {
  if (!servoCAttached) return;

  servoCWrite(SERVO_C_FORCE_ANGLE, source);
  servoCTestRunning = false;   // 手動指令優先，取消進行中的序列
  servoCCalRunning = false;

  Serial.printf("Servo C forced to %d° (source=%d), angle=%d, pulse=%dus, holding.\n",
                SERVO_C_FORCE_ANGLE, source, servoCAngle, servoCLastPulseUs);
}

// ==================== 自我測試（非阻塞） ====================

void servoCTest(int source) {
  if (!servoCAttached) {
    Serial.println("Servo C test skipped (servo not attached).");
    return;
  }

  servoCCalRunning = false;
  servoCTestRunning = true;
  servoCTestIndex = 0;

  servoCWrite(SERVO_C_TEST_STEPS[0], source);
  servoCTestNextAt = millis() + SERVO_C_TEST_STEP_MS;

  Serial.printf("Servo C self-test started (step 1/%d, angle=%d, pulse=%dus).\n",
                SERVO_C_TEST_STEP_COUNT, servoCAngle, servoCLastPulseUs);
}

bool isServoCTesting() {
  return servoCTestRunning;
}

// ==================== 脉寬校准（非阻塞） ====================

void servoCCalibration(int source) {
  if (!servoCAttached) {
    Serial.println("Servo C calibration skipped (servo not attached).");
    return;
  }

  servoCTestRunning = false;
  servoCCalRunning = true;
  servoCCalIndex = 0;

  int pulseUs = SERVO_C_CAL_PULSES_US[0];
  servoCWritePulse(pulseUs);
  servoCAngle = servoCPulseToAngle(pulseUs);
  servoCSource = source;
  servoCCalNextAt = millis() + SERVO_C_CAL_STEP_MS;

  Serial.printf("Servo C pulse calibration started (step 1/%d, pulse=%dus, approx angle=%d).\n",
                SERVO_C_CAL_STEP_COUNT, pulseUs, servoCAngle);
}

bool isServoCCalibrating() {
  return servoCCalRunning;
}

// ==================== 序列推進 ====================

void updateServoC() {
  if (!servoCAttached) return;

  // 脉寬校准序列
  if (servoCCalRunning) {
    if ((long)(millis() - servoCCalNextAt) < 0) return;

    servoCCalIndex++;
    if (servoCCalIndex >= SERVO_C_CAL_STEP_COUNT) {
      servoCCalRunning = false;
      servoCCalIndex = -1;
      Serial.println("Servo C pulse calibration finished.");
      return;
    }

    int pulseUs = SERVO_C_CAL_PULSES_US[servoCCalIndex];
    servoCWritePulse(pulseUs);
    servoCAngle = servoCPulseToAngle(pulseUs);
    servoCCalNextAt = millis() + SERVO_C_CAL_STEP_MS;

    Serial.printf("Servo C calibration step %d/%d, pulse=%dus, approx angle=%d\n",
                  servoCCalIndex + 1, SERVO_C_CAL_STEP_COUNT, pulseUs, servoCAngle);
    return;
  }

  // 自我測試序列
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

  Serial.printf("Servo C self-test step %d/%d, angle=%d, pulse=%dus\n",
                servoCTestIndex + 1, SERVO_C_TEST_STEP_COUNT,
                servoCAngle, servoCLastPulseUs);
}

// ==================== 狀態查詢 ====================

int getServoCSource() {
  return servoCSource;
}

int getServoCAngle() {
  return servoCAngle;
}
