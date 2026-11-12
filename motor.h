#pragma once

void initMotors();

// 共用：初始化單一 DC 馬達（兩路 IN 腳位）的 PWM。
// 供車輪馬達與電梯使用，確保 PWM 頻率/解析度/初始輸出一致。
void initDcMotorPins(int pin1, int pin2);

void setMotor(int pin1, int pin2, int speed);
void setMotors(int left, int right);
void stopMotors();
