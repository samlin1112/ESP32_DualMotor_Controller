#pragma once

// 電梯（Elevator）控制介面
// 直接控制：按住上升就上升、按住下降就下降，放開即停止。
// 沒有虛擬位置、軟限位或自動定位；行為與車輪馬達一致。
// 注意：ELEVATOR_* GPIO 為待硬體驗證的預設值，使用前請依實際接線修改 config.h。

void initElevator();

// PS4 右搖桿觸發：依搖桿方向與幅度持續運轉，回死區時停止
void elevatorSetUp(int speed);
void elevatorSetDown(int speed);

// Web 按住持續：按住「塔頂／地板」時以 ELEVATOR_SPEED 持續運轉，
// 放開（網頁送出 /stop 或 /elev-stop）即停止。來源標記為 WEB(1)，
// 避免已連線的 PS4 右搖桿在死區時誤停止。
void elevatorWebHoldUp();
void elevatorWebHoldDown();

// 強制停止：優先權最高
void elevatorStop();

// 保留 API（目前無需定時任務；由 updateController() 呼叫）
void updateElevator();

// 狀態查詢（0=NONE, 1=WEB, 2=PS4）
int getElevatorSource();
