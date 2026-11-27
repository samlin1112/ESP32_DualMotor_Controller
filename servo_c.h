#pragma once

// 伺服馬達 C 控制介面：左右移動到固定角度
// 注意：SERVO_C_* 參數/腳位為待硬體驗證的預設值，請依 config.h 與實際接線調整。

void initServoC();

// 移動到左側固定角度（SERVO_C_LEFT_ANGLE），到角後維持不動，直到下一次指令。
// source: 0 = 未指定, 1 = Web, 2 = PS4
void servoMoveLeft(int source = 0);

// 移動到右側固定角度（SERVO_C_RIGHT_ANGLE），到角後維持不動，直到下一次指令。
void servoMoveRight(int source = 0);

// 狀態查詢（0=NONE, 1=WEB, 2=PS4）
int getServoCSource();

// 目前角度（0~180），開機預設停在左側角度
int getServoCAngle();
