#pragma once

// 電梯（Elevator）控制介面
// 手動升降（Web 按住上升/下降、PS4 右搖桿、電梯維持）為直接控制：
// 按住即運轉、放開即停，且每次手動操作都會把虛擬位置重置為塔頂。
// 另有 Web「塔頂／地板」自動定位：依虛擬位置（假設速度穩定，以時間推算）
// 自動運轉到目標後停止，由 updateElevator() 非阻塞推進。
// 注意：ELEVATOR_* GPIO / 時間為待硬體驗證的預設值，使用前請依實際接線修改 config.h。

void initElevator();

// PS4 右搖桿觸發：依搖桿方向與幅度持續運轉，回死區時停止。
// 屬手動升降，每次呼叫皆將虛擬位置重置為塔頂。
void elevatorSetUp(int speed);
void elevatorSetDown(int speed);

// Web 按住「上升／下降」：以 ELEVATOR_SPEED 持續運轉，
// 放開（網頁送出 /elev-stop 或 /stop）即停止。來源標記為 WEB(1)，
// 避免已連線的 PS4 右搖桿在死區時誤停止。
void elevatorWebHoldUp();
void elevatorWebHoldDown();

// Web「電梯維持」：按一次即以 ELEVATOR_HOLD_SPEED 慢速上升，
// 放開按鈕仍持續運轉（閂鎖），直到 elevatorWebHoldDown()（下降）
// 或 elevatorStop()（停止）解除。來源仍為 WEB(1)，PS4 接管語意不變。
void elevatorWebHoldLatch();

// Web「塔頂」：依虛擬位置自動上升直到塔頂，抵達即停止（非阻塞）。
// Web「地板」：依虛擬位置自動下降直到地板，抵達即停止（非阻塞）。
// 兩者優先權低於手動操作；任何手動升降或停止都會取消進行中的自動定位。
void elevatorMoveToTop();
void elevatorMoveToFloor();

// 手動升降操作時呼叫：取消進行中的自動定位，並把虛擬位置重置為塔頂
// （假設操作者會手動回到塔頂後再使用自動定位）。
void elevatorResetVirtualPositionToTop();

// 強制停止：優先權最高（同時解除「電梯維持」閂鎖與進行中的自動定位）。
// 若在自動定位中停止，虛擬位置保留在目前推估值（不重置為塔頂）。
void elevatorStop();

// 定時檢查：推進「塔頂／地板」自動定位（由 updateController() 呼叫）
void updateElevator();

// 狀態查詢（0=NONE, 1=WEB, 2=PS4）
int getElevatorSource();

// 目前虛擬位置（0 = 地板，ELEVATOR_RUN_TIME_MS = 塔頂，單位 ms）
unsigned long getElevatorVirtualPositionMs();
