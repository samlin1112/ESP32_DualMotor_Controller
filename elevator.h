#pragma once

// 電梯（Elevator）控制介面
// 注意：ELEVATOR_* GPIO 為待硬體驗證的預設值，使用前請依實際接線修改 config.h。

void initElevator();

// Web 觸發：正轉 / 反轉固定時間後自動停止
void elevatorUpWeb();
void elevatorDownWeb();

// 強制停止：優先權最高
void elevatorStop();

// PS4 右搖桿觸發：依搖桿方向與幅度持續運轉，回死區時停止
void elevatorSetUp(int speed);
void elevatorSetDown(int speed);

// 定時自動停止檢查（非阻塞）
void updateElevator();

// 狀態查詢（0=NONE, 1=WEB, 2=PS4）
int getElevatorSource();