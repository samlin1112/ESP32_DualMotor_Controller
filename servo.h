#pragma once

// 伺服馬達 A 控制介面
// 注意：SERVO_A_* 參數/腳位為待硬體驗證的預設值，請依 config.h 與實際接線調整。

void initServo();

// 觸發旋轉序列（非阻塞）：0° → SERVO_A_ROTATE_ANGLE(130°) → 0°，
// 每一步維持 SERVO_A_HOLD_TIME_MS，結束後停在 0°。
// 會中斷正在進行的序列或「強制 90°」固定狀態。
// source: 0 = 未指定, 1 = Web, 2 = PS4
void triggerServoA(int source = 0);

// 強制移動到 SERVO_A_FORCE_ANGLE(90°) 並固定在該角度，不自動復原。
// 會中斷正在進行的旋轉序列；之後再按旋轉即離開 90° 並執行 0° → 130° → 0°。
// source: 0 = 未指定, 1 = Web, 2 = PS4
void forceServoA90(int source = 0);

// 非阻塞定時檢查（loop/updateController 中呼叫），推進旋轉序列
void updateServo();

// 狀態查詢（0=NONE, 1=WEB, 2=PS4）
int getServoSource();

// 伺服馬達 A 是否正在執行旋轉序列（「強制 90°」固定中不算忙碌）
bool isServoABusy();