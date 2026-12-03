#include <Arduino.h>

#include "config.h"
#include "elevator.h"
#include "servo.h"
#include "servo_c.h"
#include "stack.h"

// ==================== 堆塔序列 ====================
// 非阻塞狀態機，每一步都由 updateStack() 在 main loop 中推進。
// HTTP handler 只會呼叫 stackStart()，絕不在此等待或 delay()。

// elevator.h 的來源編碼：0=NONE, 1=WEB, 2=PS4。
// 序列使用「Web 按住」API 驅動電梯，讓既有仲裁規則保持不變：
// PS4 右搖桿仍可接管，且已連線但位於死區的右搖桿不會誤停。
static const int STACK_ELEV_SOURCE_WEB = 1;

enum StackState {
  STACK_IDLE,
  STACK_STEP_SERVO_A,      // 步驟 1：等待伺服 A 旋轉序列完成
  STACK_STEP_ELEV_UP,      // 步驟 2：電梯上升計時中
  STACK_STEP_SERVO_C,      // 步驟 3：伺服 C 右移後的停留計時
  STACK_STEP_ELEV_DOWN     // 步驟 4：電梯下降計時中
};

static StackState stackState = STACK_IDLE;
static int stackSource = 0;
static unsigned long stackStepAt = 0;

// 只停止「本序列正在驅動」的電梯，避免誤停 PS4 或手動按住的電梯。
static void stopOwnElevator() {
  if (stackState == STACK_STEP_ELEV_UP ||
      stackState == STACK_STEP_ELEV_DOWN) {
    elevatorStop();
  }
}

// 電梯被外部（PS4 右搖桿／手動停止）改變來源時，放棄序列。
// 此時不要呼叫 elevatorStop()，否則會誤停已經接管的使用者電梯。
static bool elevatorTakenOver() {
  return getElevatorSource() != STACK_ELEV_SOURCE_WEB;
}

static void finishStack() {
  stackState = STACK_IDLE;
  stackSource = 0;
}

void stackStart(int source) {
  // 重新啟動：先釋放前一次序列可能持有的電梯，再從頭開始。
  if (stackState != STACK_IDLE) {
    stopOwnElevator();
  }

  stackSource = source;
  stackStepAt = millis();
  stackState = STACK_STEP_SERVO_A;

  // 步驟 1：伺服馬達 A 旋轉一次（0° → 130° → 0°，非阻塞）。
  // 由 updateStack() 等待 servo.cpp 的序列真正結束後才進入下一步。
  triggerServoA(source);

  Serial.printf("[STACK] 開始（source=%d）：步驟 1/4 伺服 A 旋轉。\n", source);
}

void updateStack() {
  if (stackState == STACK_IDLE) return;

  unsigned long now = millis();

  switch (stackState) {
    case STACK_STEP_SERVO_A:
      // 等伺服 A 回到 IDLE；安全上限避免序列異常時無限期卡住。
      // 以 (long)(now - at) 判斷，可正確跨越 millis() 溢位。
      if (isServoABusy() &&
          (long)(now - stackStepAt) < (long)STACK_SERVO_A_TIMEOUT_MS) {
        return;
      }

      // 步驟 2：電梯上升一段時間。
      elevatorWebHoldUp();
      stackState = STACK_STEP_ELEV_UP;
      stackStepAt = now;
      Serial.printf("[STACK] 步驟 2/4：電梯上升 %lu ms。\n",
                    STACK_ELEVATOR_UP_MS);
      break;

    case STACK_STEP_ELEV_UP:
      if (elevatorTakenOver()) {
        Serial.println("[STACK] 電梯被外部接管，序列中止（不停止電梯）。");
        finishStack();
        return;
      }
      if ((long)(now - stackStepAt) < (long)STACK_ELEVATOR_UP_MS) return;

      elevatorStop();
      // 步驟 3：伺服馬達 C 右移。
      servoMoveRight(stackSource);
      stackState = STACK_STEP_SERVO_C;
      stackStepAt = now;
      Serial.printf("[STACK] 步驟 3/4：伺服 C 右移，停留 %lu ms。\n",
                    STACK_SERVO_C_HOLD_MS);
      break;

    case STACK_STEP_SERVO_C:
      // 伺服無位置回饋，保留一小段時間讓機構實際移動到位。
      if ((long)(now - stackStepAt) < (long)STACK_SERVO_C_HOLD_MS) return;

      // 步驟 4：電梯下降一段時間。
      elevatorWebHoldDown();
      stackState = STACK_STEP_ELEV_DOWN;
      stackStepAt = now;
      Serial.printf("[STACK] 步驟 4/4：電梯下降 %lu ms。\n",
                    STACK_ELEVATOR_DOWN_MS);
      break;

    case STACK_STEP_ELEV_DOWN:
      if (elevatorTakenOver()) {
        Serial.println("[STACK] 電梯被外部接管，序列中止（不停止電梯）。");
        finishStack();
        return;
      }
      if ((long)(now - stackStepAt) < (long)STACK_ELEVATOR_DOWN_MS) return;

      elevatorStop();
      finishStack();
      Serial.println("[STACK] 序列完成，電梯已停止。");
      break;

    default:
      // 保險：異常狀態直接回到安全狀態。
      stopOwnElevator();
      finishStack();
      break;
  }
}
