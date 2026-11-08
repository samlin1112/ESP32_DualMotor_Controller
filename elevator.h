#pragma once

// 電梯（Elevator）控制介面
// 注意：ELEVATOR_* GPIO 為待硬體驗證的預設值，使用前請依實際接線修改 config.h。

void initElevator();

// Web 觸發：移動到三個指定高度（塔頂 / 梯子 / 地板）
void elevatorTopWeb();
void elevatorLadderWeb();
void elevatorFloorWeb();

// 相容舊介面與其他命名（行為：依目前虛擬位置移動到對應高度）
void elevatorToTopWeb();
void elevatorToLadderWeb();
void elevatorToFloorWeb();
void elevatorTowerTopWeb();
void elevatorTowerWeb();
void elevatorMiddleWeb();
void elevatorBottomWeb();

// 舊版 Web 上升 / 下降（各移動一層）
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