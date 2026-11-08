#include <Arduino.h>

#include "config.h"
#include "door.h"
#include <ESP32Servo.h>

// ==================== 伺服馬達 B（門）狀態 ====================

static Servo servoB;
static bool servoBAttached = false;

enum DoorState { DOOR_CLOSED, DOOR_OPEN };
static DoorState doorState = DOOR_CLOSED;
static int doorSource = 0; // 0=NONE, 1=WEB, 2=PS4

// ==================== 初始化 ====================

void initDoor() {
  servoB.attach(SERVO_B_PIN);
  servoB.write(SERVO_B_HOME_ANGLE);

  servoBAttached = servoB.attached();
  doorState = DOOR_CLOSED;
  doorSource = 0;

  Serial.println("Door (servo B) initialized.");
}

// ==================== 開門 ====================

void doorOpen(int source) {
  if (!servoBAttached) return;

  int targetAngle = constrain(SERVO_B_OPEN_ANGLE, 0, 180);
  servoB.write(targetAngle);

  doorState = DOOR_OPEN;
  doorSource = source;

  Serial.printf("Door opened (source=%d), angle=%d\n", source, targetAngle);
}

// ==================== 關門 ====================

void doorClose(int source) {
  if (!servoBAttached) return;

  int targetAngle = constrain(SERVO_B_HOME_ANGLE, 0, 180);
  servoB.write(targetAngle);

  doorState = DOOR_CLOSED;
  doorSource = source;

  Serial.printf("Door closed (source=%d), angle=%d\n", source, targetAngle);
}

// ==================== 狀態查詢 ====================

int getDoorSource() {
  return doorSource;
}

bool isDoorOpen() {
  return doorState == DOOR_OPEN;
}