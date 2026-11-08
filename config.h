#pragma once

// ==================== Wi-Fi ====================
// 請填入自己的手機熱點或 Wi-Fi 資訊
#define WIFI_SSID     "vivo X90"
#define WIFI_PASSWORD "248163264128256"

// ==================== DRV8833 腳位 ====================

// 左馬達
constexpr int MOTOR_LEFT_IN1 = 5;
constexpr int MOTOR_LEFT_IN2 = 18;

// 右馬達
constexpr int MOTOR_RIGHT_IN1 = 19;
constexpr int MOTOR_RIGHT_IN2 = 21;

// ==================== PS4 / 搖桿設定 ====================

constexpr int JOYSTICK_DEAD_ZONE = 35;
constexpr int TAKEOVER_THRESHOLD = 45;

// PWM 範圍：0~255
constexpr int MOTOR_PWM_MAX = 255;
