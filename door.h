#pragma once

// 門（Door）控制介面：使用伺服馬達 B 實作開門/關門
// 注意：SERVO_B_* GPIO 與角度為待硬體驗證的預設值，請依 config.h 與實際接線調整。

void initDoor();

// Web/PS4 觸發開門：旋轉到開啟角度
void doorOpen(int source = 0);

// Web/PS4 觸發關門：旋轉回原位
void doorClose(int source = 0);

// 狀態查詢：0=NONE, 1=WEB, 2=PS4
int getDoorSource();

// 是否為開啟狀態
bool isDoorOpen();