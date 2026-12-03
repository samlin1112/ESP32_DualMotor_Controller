#include <Arduino.h>
#include "config.h"
#include "motor.h"
#include "controller.h"
#include "elevator.h"
#include "servo.h"
#include "door.h"
#include "servo_c.h"
#include "stack.h"
// ==================== PS4 ====================

static ControllerPtr myController = nullptr;

// ==================== 控制權 ====================

static ControlMode controlMode = NONE;

// 網頁操作時記錄 PS4 當前位置
static int webBaseX = 0;
static int webBaseY = 0;

// ==================== 網頁定速 ====================

static bool fixedSpeedEnabled = false;
static int fixedSpeed = 0;

// 記錄網頁最後一次設定的馬達輸出
static int webLeft = 0;
static int webRight = 0;

static inline int applyDeadZone(int value) {
  return (abs(value) < JOYSTICK_DEAD_ZONE) ? 0 : value;
}

// 控制映射：|value| ∈ [死區, 511] 線性重映射到 [0, 511]。
// 原本死區邊緣會直接跳到約 35 PWM（速度突跳）；重映射後小幅操作
// 可從 0 平滑起速，低速解析度更細（精度優化）。
static inline int applyDeadZoneRemap(int value) {
  int magnitude = abs(value);
  if (magnitude < JOYSTICK_DEAD_ZONE) return 0;

  int span = 512 - JOYSTICK_DEAD_ZONE;
  int mapped = (long)(magnitude - JOYSTICK_DEAD_ZONE) * 512 / span;
  if (mapped > 511) mapped = 511;
  return (value < 0) ? -mapped : mapped;
}

static inline void updateControl(ControlMode mode, int left, int right) {
  controlMode = mode;
  setMotors(left, right);
}

static void recordWebBaseline() {
  if (myController && myController->isConnected()) {
    webBaseX = applyDeadZone(myController->axisX());
    webBaseY = applyDeadZone(myController->axisY());
  } else {
    webBaseX = 0;
    webBaseY = 0;
  }
}

// 將網頁方向指令轉換成固定 PWM。
// 例如 (-255, 255) 搭配速度 120，會變成 (-120, 120)。
static void applyWebSpeed(int left, int right) {
  if (fixedSpeedEnabled) {
    int maxValue = max(abs(left), abs(right));

    if (maxValue > 0) {
      left = (long)left * fixedSpeed / maxValue;
      right = (long)right * fixedSpeed / maxValue;
    }
  }

  webLeft = left;
  webRight = right;
}

// ==================== PS4 連線事件 ====================

static void onConnectedController(ControllerPtr ctl) {
  myController = ctl;

  webBaseX = applyDeadZone(ctl->axisX());
  webBaseY = applyDeadZone(ctl->axisY());

  Serial.println("PS4 CONNECTED!");
}

static void onDisconnectedController(ControllerPtr ctl) {
  if (myController != ctl) return;

  myController = nullptr;
  Serial.println("PS4 DISCONNECTED!");

  if (controlMode == BLUETOOTH) {
    if (fixedSpeedEnabled) {
      updateControl(WEB, webLeft, webRight);
    } else {
      stopMotors();
      controlMode = NONE;
    }

    Serial.println("Motors restored/stopped.");
  }

  // PS4 斷線時停止電梯（僅停止手把控制的電梯）
  if (getElevatorSource() == 2) {
    elevatorStop();
  }
}

// ==================== 初始化 ====================

void initController() {
  BP32.setup(
    &onConnectedController,
    &onDisconnectedController
  );

  Serial.println("Waiting for PS4 controller...");
}

// ==================== 網頁控制介面 ====================

void webCommand(int left, int right) {
  recordWebBaseline();
  applyWebSpeed(left, right);

  updateControl(WEB, webLeft, webRight);

  Serial.printf("WEB | L:%d R:%d\n", webLeft, webRight);
}

void setFixedSpeed(int speed) {
  fixedSpeed = constrain(speed, 0, MOTOR_PWM_MAX);
  fixedSpeedEnabled = true;

  recordWebBaseline();

  // 設定定速時預設為前進
  webLeft = fixedSpeed;
  webRight = fixedSpeed;

  updateControl(WEB, webLeft, webRight);

  Serial.printf("Fixed Speed: %d\n", fixedSpeed);
}

void cancelFixedSpeed() {
  fixedSpeedEnabled = false;
  fixedSpeed = 0;

  webLeft = 0;
  webRight = 0;

  recordWebBaseline();
  updateControl(WEB, 0, 0);

  Serial.println("Fixed Speed Cancelled!");
}

// ==================== PS4 控制 ====================

static void handlePS4() {
  if (!myController || !myController->isConnected()) return;

  // 原始軸值供接管判定使用；控制值使用重映射後的 x/y
  int rawX = myController->axisX();
  int rawY = myController->axisY();

  int x = applyDeadZoneRemap(rawX);
  int y = applyDeadZoneRemap(rawY);

  // 網頁控制時，必須有新的明顯搖桿操作才能接管
  // （與 webBase 的位移量用「原始軸值」比較，閾值語意與先前一致）
  if (controlMode == WEB) {
    if (x == 0 && y == 0) return;

    if (abs(rawX - webBaseX) < TAKEOVER_THRESHOLD &&
        abs(rawY - webBaseY) < TAKEOVER_THRESHOLD) {
      return;
    }
  }

  // 搖桿回中央：不論定速是否啟用，皆停止馬達
  if (x == 0 && y == 0) {
    if (controlMode == BLUETOOTH) {
      stopMotors();
      controlMode = NONE;
    }
    return;
  }

  int throttle = -y;
  int turn = x;

  int left = throttle + turn;
  int right = throttle - turn;

  int maxValue = max(abs(left), abs(right));
  if (maxValue == 0) return;

  if (fixedSpeedEnabled) {
    // 定速模式：搖桿只決定方向，不決定速度大小
    left = (long)left * fixedSpeed / maxValue;
    right = (long)right * fixedSpeed / maxValue;
  } else {
    // 一般模式：保留原本比例式油門
    if (maxValue > 512) {
      left = (long)left * 512 / maxValue;
      right = (long)right * 512 / maxValue;
    }

    left = left * MOTOR_PWM_MAX / 512;
    right = right * MOTOR_PWM_MAX / 512;
  }

  updateControl(BLUETOOTH, left, right);
}

// ==================== PS4 右搖桿電梯控制 ====================

static void handleElevatorPS4() {
  if (!myController || !myController->isConnected()) return;

  // 電梯速度同樣使用重映射，小幅操作可得到較低且平順的速度
  int ry = applyDeadZoneRemap(myController->axisRY());

  // 搖桿回死區：只停止手把本身控制的電梯
  if (ry == 0) {
    if (getElevatorSource() == 2) {
      elevatorStop();
    }
    return;
  }

  // Web 自動電梯運轉中，手動右搖桿優先 takeover（先停止再切換）
  if (getElevatorSource() == 1) {
    Serial.println("[ELEV] PS4 右搖桿接管 → 中止 Web 自動運轉");
    elevatorStop();
  }

  int magnitude = abs(ry) * MOTOR_PWM_MAX / 512;
  if (magnitude < 1) magnitude = 1;

  // 上推（負值）= 上升，下推（正值）= 下降
  if (ry < 0) {
    elevatorSetUp(magnitude);
  } else {
    elevatorSetDown(magnitude);
  }
}

static void handleServoPS4() {
  if (!myController || !myController->isConnected()) return;

  static bool previousServoButton = false;

  // 使用 PS4 Cross (X) 鈕作為伺服馬達 A 的功能鍵（邊緣觸發）
  bool currentServoButton = myController->a();

  if (currentServoButton && !previousServoButton) {
    triggerServoA(2); // 2 = PS4 來源
  }

  previousServoButton = currentServoButton;
}

static void handleDoorPS4() {
  if (!myController || !myController->isConnected()) return;

  static bool previousOpenButton = false;
  static bool previousCloseButton = false;

  // PS4 buttons: Square (x) or R1 = 開門; Circle (b) or L1 = 關門 (邊緣觸發)
  bool currentOpenButton = myController->x() || myController->r1();
  bool currentCloseButton = myController->b() || myController->l1();

  if (currentOpenButton && !previousOpenButton) {
    doorOpen(2); // 2 = PS4 來源
  }

  if (currentCloseButton && !previousCloseButton) {
    doorClose(2); // 2 = PS4 來源
  }

  previousOpenButton = currentOpenButton;
  previousCloseButton = currentCloseButton;
}

// 伺服馬達 C：D-pad 左/右移到固定角度（邊緣觸發）
static void handleServoCPS4() {
  if (!myController || !myController->isConnected()) return;

  static bool previousLeftButton = false;
  static bool previousRightButton = false;

  // PS4 D-pad 左 = 移到左角度；D-pad 右 = 移到右角度
  bool currentLeftButton  = (myController->dpad() & DPAD_LEFT)  != 0;
  bool currentRightButton = (myController->dpad() & DPAD_RIGHT) != 0;

  if (currentLeftButton && !previousLeftButton) {
    servoMoveLeft(2); // 2 = PS4 來源
  }

  if (currentRightButton && !previousRightButton) {
    servoMoveRight(2); // 2 = PS4 來源
  }

  previousLeftButton = currentLeftButton;
  previousRightButton = currentRightButton;
}

void updateController() {
  BP32.update();
  handlePS4();
  handleElevatorPS4();
  handleServoPS4();
  handleDoorPS4();
  handleServoCPS4();
  updateElevator();
  updateServo();
  updateServoC();
  updateStack();   // 堆塔序列：放在伺服 A/C 更新之後，確保等到旋轉完成的下一圈才推進
}

// ==================== 狀態查詢（供網頁顯示） ====================

bool isFixedSpeedEnabled() {
  return fixedSpeedEnabled;
}

int getFixedSpeed() {
  return fixedSpeed;
}

ControlMode getControlMode() {
  return controlMode;
}

const char* getControlModeName() {
  switch (controlMode) {
    case BLUETOOTH: return "PS4 藍牙";
    case WEB:       return "手機網頁";
    default:        return "無";
  }
}
