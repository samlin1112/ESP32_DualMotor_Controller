#pragma once

// 堆塔自動序列（Web「堆塔」按鈕）
// 順序：伺服馬達 A 旋轉一次 → 電梯上升一段時間 → 伺服馬達 C 右移
//       → 電梯下降一段時間 → 停止電梯。
//
// 全程非阻塞：HTTP handler 只呼叫 stackStart()，
// 後續步驟由 updateController() 每圈呼叫 updateStack() 推進，
// 避免使用 delay() 阻塞 PS4／Web／Wi-Fi 與其他伺服序列。
//
// 注意：時間參數定義在 config.h（STACK_*_MS），皆為待硬體驗證的預設值。

// 啟動（或重新啟動）序列。source: 0 = 未指定, 1 = Web, 2 = PS4
void stackStart(int source = 0);

// 由 updateController() 每圈呼叫，推進序列
void updateStack();
