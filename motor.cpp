#include <Arduino.h>
#include "config.h"
#include "motor.h"

void initMotors() {
  analogWriteResolution(8);

  pinMode(MOTOR_LEFT_IN1, OUTPUT);
  pinMode(MOTOR_LEFT_IN2, OUTPUT);
  pinMode(MOTOR_RIGHT_IN1, OUTPUT);
  pinMode(MOTOR_RIGHT_IN2, OUTPUT);
}

void setMotor(int pin1, int pin2, int speed) {
  speed = constrain(speed, -MOTOR_PWM_MAX, MOTOR_PWM_MAX);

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
}

void setMotors(int left, int right) {
  setMotor(MOTOR_LEFT_IN1, MOTOR_LEFT_IN2, left);
  setMotor(MOTOR_RIGHT_IN1, MOTOR_RIGHT_IN2, right);
}

void stopMotors() {
  setMotors(0, 0);
}
