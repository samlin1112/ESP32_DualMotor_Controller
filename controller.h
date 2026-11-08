#pragma once

#include <Bluepad32.h>

enum ControlMode {
  NONE,
  BLUETOOTH,
  WEB
};

void initController();
void updateController();

void webCommand(int left, int right);
void setFixedSpeed(int speed);
void cancelFixedSpeed();

bool isFixedSpeedEnabled();
int getFixedSpeed();
ControlMode getControlMode();
const char* getControlModeName();
