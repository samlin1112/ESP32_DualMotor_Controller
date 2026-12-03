#pragma once

// 伺服馬達 C 控制介面：左右移動到固定角度
// 注意：SERVO_C_* 參數/腳位為待硬體驗證的預設值，請依 config.h 與實際接線調整。
// 角度為邏輯值，實際脉寬由 SERVO_C_LEFT_PULSE_US / SERVO_C_RIGHT_PULSE_US 決定（見 config.h）。

void initServoC();

// 移動到左側固定角度（SERVO_C_LEFT_ANGLE → SERVO_C_LEFT_PULSE_US），
// 停留 SERVO_C_RETURN_HOLD_MS 讓伺服轉到位後，自動回到 SERVO_C_FORCE_ANGLE（非阻塞）。
// 任何來源（Web／PS4／堆塔序列）皆適用；重複呼叫會以最後一次為準重新計時。
// source: 0 = 未指定, 1 = Web, 2 = PS4
void servoMoveLeft(int source = 0);

// 移動到右側固定角度（SERVO_C_RIGHT_ANGLE → SERVO_C_RIGHT_PULSE_US），
// 停留 SERVO_C_RETURN_HOLD_MS 後自動回到 SERVO_C_FORCE_ANGLE（行為同上）。
void servoMoveRight(int source = 0);

// 強制移動到 SERVO_C_FORCE_ANGLE 並固定在該角度，不自動復原；
// 同時取消正在等待的「左右移動後自動回中」。
// 與左移/右移相同：會中斷正在進行的自我測試／脉寬校准序列。
// source: 0 = 未指定, 1 = Web, 2 = PS4
void forceServoC90(int source = 0);

// 自我測試：依序 90° → 左 → 右 → SERVO_C_FORCE_ANGLE，每步停留 1.5 秒後自動結束（非阻塞）。
// 用途：區分「角度超出機構行程」與「訊號/供電異常」兩類故障。
void servoCTest(int source = 0);

// 脉寬校准：依序輸出 SERVO_C_CAL_PULSES_US 的每個脉寬，每步停留 1.5 秒後自動結束（非阻塞），
// 最後一段完整停留後同樣自動回到 SERVO_C_FORCE_ANGLE。
// 用途：用肉眼量出這顆伺服的實際左右端點，再把數值回填到 config.h 的 LEFT/RIGHT_PULSE_US。
void servoCCalibration(int source = 0);

// 測試是否仍在執行中
bool isServoCTesting();
bool isServoCCalibrating();

// 由主迴圈（updateController）呼叫，推進自我測試／脉寬校准序列
void updateServoC();

// 狀態查詢（0=NONE, 1=WEB, 2=PS4）
int getServoCSource();

// 目前邏輯角度（SERVO_C_LEFT_ANGLE ~ SERVO_C_RIGHT_ANGLE，目前 0~110），開機預設停在左側角度
int getServoCAngle();
