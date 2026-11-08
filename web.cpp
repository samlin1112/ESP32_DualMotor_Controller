#include <Arduino.h>
#include <WebServer.h>
#include "controller.h"
#include "elevator.h"
#include "web.h"

static WebServer server(80);

static String getHTML() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html lang="zh-TW">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>ESP32 雙馬達控制</title>
<style>
body {
  font-family: Arial, sans-serif;
  text-align: center;
  margin: 25px 10px;
  background: #f4f4f4;
}
h1 { color: #333; }
.info { font-size: 18px; margin: 20px; }
.speed-box {
  background: white;
  padding: 20px;
  margin: 20px auto;
  max-width: 350px;
  border-radius: 15px;
}
input {
  width: 100px;
  height: 40px;
  font-size: 20px;
  text-align: center;
  border: 1px solid #ccc;
  border-radius: 8px;
}
button {
  width: 105px;
  height: 65px;
  margin: 6px;
  border: none;
  border-radius: 12px;
  font-size: 20px;
  color: white;
  background: #4CAF50;
  cursor: pointer;
}
button:active { opacity: 0.6; }
.turn { background: #2196F3; }
.stop { background: #e53935; }
.speed-btn {
  width: 125px;
  height: 48px;
  font-size: 17px;
  background: #673AB7;
}
.cancel-btn {
  width: 145px;
  height: 48px;
  font-size: 17px;
  background: #e53935;
}
</style>
</head>
<body>

<h1>ESP32 雙馬達控制</h1>

<div class="info">
控制來源：%MODE%
</div>

<div class="speed-box">
<h2>定速控制</h2>
<p>目前定速：<b>%SPEED%</b></p>
<p>定速狀態：<b>%SPEED_STATUS%</b></p>

<form action="/speed" method="GET">
<p>
<input type="number" name="speed" min="0" max="255"
value="%SPEED%" required>
</p>
<button class="speed-btn" type="submit">設定定速</button>
</form>

<a href="/cancel-speed">
<button class="cancel-btn">取消定速</button>
</a>
</div>

<h2>方向控制</h2>

<p><a href="/forward"><button>前進</button></a></p>

<p>
<a href="/left"><button class="turn">左轉</button></a>
<a href="/stop"><button class="stop">停止</button></a>
<a href="/right"><button class="turn">右轉</button></a>
</p>

<p><a href="/backward"><button>後退</button></a></p>

<h2>電梯控制</h2>

<p>
<a href="/elev-up"><button>上升</button></a>
<a href="/elev-stop"><button class="stop">停止</button></a>
<a href="/elev-down"><button>下降</button></a>
</p>

</body>
</html>
)rawliteral";

  html.replace("%MODE%", getControlModeName());
  html.replace("%SPEED%", String(getFixedSpeed()));
  html.replace(
    "%SPEED_STATUS%",
    isFixedSpeedEnabled() ? "啟用中" : "已取消"
  );

  return html;
}

static void sendHTML() {
  server.send(200, "text/html; charset=utf-8", getHTML());
}

void setupWebServer() {
  server.on("/", HTTP_GET, []() {
    sendHTML();
  });

  server.on("/speed", HTTP_GET, []() {
    if (server.hasArg("speed")) {
      String value = server.arg("speed");

      // 僅接受完整的非負整數，避免 toInt() 將錯誤輸入轉成 0
      bool valid = value.length() > 0;
      for (unsigned int i = 0; i < value.length(); i++) {
        if (!isDigit(value[i])) {
          valid = false;
          break;
        }
      }

      if (valid) {
        int speed = constrain(value.toInt(), 0, 255);
        setFixedSpeed(speed);
      }
    }

    sendHTML();
  });

  server.on("/cancel-speed", HTTP_GET, []() {
    cancelFixedSpeed();
    sendHTML();
  });

  server.on("/forward", HTTP_GET, []() {
    webCommand(255, 255);
    sendHTML();
  });

  server.on("/backward", HTTP_GET, []() {
    webCommand(-255, -255);
    sendHTML();
  });

  server.on("/left", HTTP_GET, []() {
    webCommand(-255, 255);
    sendHTML();
  });

  server.on("/right", HTTP_GET, []() {
    webCommand(255, -255);
    sendHTML();
  });

  server.on("/stop", HTTP_GET, []() {
    webCommand(0, 0);
    elevatorStop();
    sendHTML();
  });

  server.on("/elev-up", HTTP_GET, []() {
    elevatorUpWeb();
    sendHTML();
  });

  server.on("/elev-down", HTTP_GET, []() {
    elevatorDownWeb();
    sendHTML();
  });

  server.on("/elev-stop", HTTP_GET, []() {
    elevatorStop();
    sendHTML();
  });

  server.begin();
  Serial.println("Web Server Started!");
}

void handleWebClient() {
  server.handleClient();
}
