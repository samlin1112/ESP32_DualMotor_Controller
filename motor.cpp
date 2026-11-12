#include <Arduino.h>
#include "config.h"
#include "motor.h"

// 初始化單一 PWM 腳位：
// 設為 OUTPUT 並先輸出 0%（附加 LEDC 通道），避免開機瞬間馬達抖動。
// PWM 頻率由 initMotors() 呼叫 analogWriteFrequency() 統一設定
//（此 core 為全域設定：一次套用到所有 analogWrite 通道，含之後新增的電梯通道）。
static void initDcPwmPin(int pin) {
  pinMode(pin, OUTPUT);
  analogWrite(pin, 0);
}

void initDcMotorPins(int pin1, int pin2) {
  initDcPwmPin(pin1);
  initDcPwmPin(pin2);
}

void initMotors() {
  analogWriteResolution(8);

  initDcMotorPins(MOTOR_LEFT_IN1, MOTOR_LEFT_IN2);
  initDcMotorPins(MOTOR_RIGHT_IN1, MOTOR_RIGHT_IN2);

  if (MOTOR_PWM_FREQUENCY_HZ > 0) {
    analogWriteFrequency(MOTOR_PWM_FREQUENCY_HZ);
  }
}

struct MotorChannelCache {
  int pin1 = 0;
  int pin2 = 0;
  int speed = 0;
  bool hasValue = false;
};

static MotorChannelCache motorCaches[8];
static int motorCacheCount = 0;

static MotorChannelCache* getMotorChannelCache(int pin1, int pin2) {
  for (int i = 0; i < motorCacheCount; i++) {
    if (motorCaches[i].pin1 == pin1 && motorCaches[i].pin2 == pin2) {
      return &motorCaches[i];
    }
  }

  if (motorCacheCount < 8) {
    MotorChannelCache* cache = &motorCaches[motorCacheCount++];
    cache->pin1 = pin1;
    cache->pin2 = pin2;
    cache->speed = 0;
    cache->hasValue = false;
    return cache;
  }

  return nullptr;
}

void setMotor(int pin1, int pin2, int speed) {
  speed = constrain(speed, -MOTOR_PWM_MAX, MOTOR_PWM_MAX);

  MotorChannelCache* cache = getMotorChannelCache(pin1, pin2);
  if (cache != nullptr && cache->hasValue && cache->speed == speed) {
    return;
  }

  if (speed > 0) {
    analogWrite(pin1, speed);
    analogWrite(pin2, 0);
  } else if (speed < 0) {
    analogWrite(pin1, 0);
    analogWrite(pin2, -speed);
  } else {
    // DRV8833 滑行停止
    analogWrite(pin1, 0);
    analogWrite(pin2, 0);
  }

  if (cache != nullptr) {
    cache->speed = speed;
    cache->hasValue = true;
  }
}

void setMotors(int left, int right) {
  setMotor(MOTOR_LEFT_IN1, MOTOR_LEFT_IN2, left);
  setMotor(MOTOR_RIGHT_IN1, MOTOR_RIGHT_IN2, right);
}

void stopMotors() {
  setMotors(0, 0);
}
