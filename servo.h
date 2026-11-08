#pragma once

// 伺服馬達 A 控制介面
// 注意：SERVO_A_* 參數/腳位為待硬體驗證的預設值，請依 config.h 與實際接線調整。

void initServo();

// 觸發伺服馬達 A 旋轉固定角度，時間到後自動恢復原位。
// source: 0 = 未指定, 1 = Web, 2 = PS4
void triggerServoA(int source = 0);

// 非阻塞定时檢查（loop/updateController 中呼叫）
void updateServo();

// 狀態查詢（0=NONE, 1=WEB, 2=PS4）
int getServoSource();

// 伺服馬達 A 是否正在作動中
bool isServoABusy();