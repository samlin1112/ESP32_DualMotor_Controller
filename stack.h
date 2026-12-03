#pragma once

// 自動序列（Web「堆塔」／「送上去」按鈕）
//
// 步驟 1：伺服馬達 A 旋轉一次
// 步驟 2：電梯上升一段時間
// 步驟 3（僅堆塔）：伺服馬達 C 右移（servo_c 內部於停留後自動回中）
// 步驟 4（僅堆塔）：電梯下降一段時間 → 停止電梯
// 步驟 5（僅堆塔）：伺服馬達 C 左移（同樣自動回中）→ 結束
//
// 全程非阻塞：HTTP handler 只呼叫 stackStart()，
// 後續步驟由 updateController() 每圈呼叫 updateStack() 推進，
// 避免使用 delay() 阻塞 PS4／Web／Wi-Fi 與其他伺服序列。
//
// 注意：時間參數定義在 config.h（STACK_*_MS），皆為待硬體驗證的預設值。

enum StackMode {
  STACK_MODE_FULL,      // 堆塔：完整五步驟
  STACK_MODE_UP_ONLY    // 送上去：只做前兩步驟（伺服 A 旋轉 + 電梯上升）
};

// 啟動（或重新啟動）序列。
// source: 0 = 未指定, 1 = Web, 2 = PS4
// mode:   預設為 STACK_MODE_FULL，維持既有「堆塔」呼叫相容
void stackStart(int source = 0, StackMode mode = STACK_MODE_FULL);

// 由 updateController() 每圈呼叫，推進序列
void updateStack();
