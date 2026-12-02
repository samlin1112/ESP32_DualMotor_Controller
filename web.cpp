#include <Arduino.h>
#include <WebServer.h>
#include "controller.h"
#include "elevator.h"
#include "servo.h"
#include "door.h"
#include "servo_c.h"
#include "web.h"

static WebServer server(80);

static const String& getHTML() {
  ControlMode mode = getControlMode();
  int speed = getFixedSpeed();
  bool status = isFixedSpeedEnabled();

  static String cachedHTML;
  static ControlMode cachedMode = NONE;
  static int cachedSpeed = -1;
  static bool cachedStatus = false;
  static bool hasCache = false;

  if (hasCache && cachedMode == mode && cachedSpeed == speed &&
      cachedStatus == status && cachedHTML.length() > 0) {
    return cachedHTML;
  }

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
button.hold {
  touch-action: none;
  -webkit-user-select: none;
  user-select: none;
}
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

<div class="info" id="mode">
控制來源：%MODE%
</div>

<div class="speed-box">
<h2>定速控制</h2>
<p>目前定速：<b id="speed">%SPEED%</b></p>
<p>定速狀態：<b id="speedstatus">%SPEED_STATUS%</b></p>

<form id="speedForm">
<p>
<input id="speedInput" type="number" name="speed" min="0" max="255"
value="%SPEED%" required>
</p>
<button class="speed-btn" type="submit">設定定速</button>
</form>

<a href="/cancel-speed">
<button class="cancel-btn">取消定速</button>
</a>
</div>

<h2>方向控制</h2>

<p><button class="hold" data-cmd="/forward">前進</button></p>

<p>
<button class="hold turn" data-cmd="/left">左轉</button>
<a href="/stop"><button class="stop">停止</button></a>
<button class="hold turn" data-cmd="/right">右轉</button>
</p>

<p><button class="hold" data-cmd="/backward">後退</button></p>

<h2>電梯控制</h2>

<p>
<a href="/elev-top"><button>塔頂</button></a>
<a href="/elev-floor"><button>地板</button></a>
<a href="/elev-stop"><button class="stop">停止</button></a>
</p>

<h2>伺服馬達 A</h2>

<p>
<a href="/servo-a"><button>旋轉 A</button></a>
</p>

<h2>門（伺服馬達 B）</h2>

<p>
<a href="/door-open"><button>開門</button></a>
<a href="/door-close"><button>關門</button></a>
</p>

<h2>伺服馬達 C（左右移動）</h2>

<p>
<a href="/servo-c-left"><button class="turn">左移</button></a>
<a href="/servo-c-right"><button class="turn">右移</button></a>
<a href="/servo-c-test"><button>左右測試</button></a>
<a href="/servo-c-cal"><button>脉寬校准</button></a>
</p>

<script>
function updateStatus(html) {
  try {
    var doc = new DOMParser().parseFromString(html, 'text/html');
    var mode = doc.getElementById('mode');
    if (mode) document.getElementById('mode').innerHTML = mode.innerHTML;
    var speed = doc.getElementById('speed');
    if (speed) document.getElementById('speed').textContent = speed.textContent;
    var status = doc.getElementById('speedstatus');
    if (status) document.getElementById('speedstatus').textContent = status.textContent;
    var input = doc.getElementById('speedInput');
    if (input) document.getElementById('speedInput').value = input.value;
  } catch (e) {}
}
function sendFetch(url) {
  fetch(url).then(function(r){ return r.text(); }).then(updateStatus).catch(function(){});
}
// 方向鍵：按住持續運轉，放開（或中斷）立即停止
var heldCmd = null;
function releaseHold() {
  if (heldCmd === null) return;
  heldCmd = null;
  sendFetch('/stop');
}
document.addEventListener('pointerdown', function(e) {
  var b = e.target.closest('button.hold');
  if (!b) return;
  e.preventDefault();
  var cmd = b.getAttribute('data-cmd');
  if (heldCmd === cmd) return;
  heldCmd = cmd;
  sendFetch(cmd);
});
document.addEventListener('pointerup', releaseHold);
document.addEventListener('pointercancel', releaseHold);
window.addEventListener('blur', releaseHold);
document.addEventListener('visibilitychange', function() {
  if (document.hidden) releaseHold();
});
document.addEventListener('click', function(e) {
  var a = e.target.closest('a');
  if (a && a.getAttribute('href')) {
    e.preventDefault();
    sendFetch(a.getAttribute('href'));
  }
});
document.addEventListener('submit', function(e) {
  if (e.target && e.target.id === 'speedForm') {
    e.preventDefault();
    var input = document.getElementById('speedInput');
    sendFetch('/speed?speed=' + encodeURIComponent(input.value));
  }
});
</script>
</body>
</html>
)rawliteral";

  html.replace("%MODE%", getControlModeName());
  html.replace("%SPEED%", String(getFixedSpeed()));
  html.replace(
    "%SPEED_STATUS%",
    isFixedSpeedEnabled() ? "啟用中" : "已取消"
  );

  cachedHTML = html;
  cachedMode = mode;
  cachedSpeed = speed;
  cachedStatus = status;
  hasCache = true;

  return cachedHTML;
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

  server.on("/elev-top", HTTP_GET, []() {
    elevatorTopWeb();
    sendHTML();
  });

  // 相容舊路由：兩層版已無中層，等同 /elev-top（頁面不再顯示此按鈕）
  server.on("/elev-ladder", HTTP_GET, []() {
    elevatorLadderWeb();
    sendHTML();
  });

  server.on("/elev-floor", HTTP_GET, []() {
    elevatorFloorWeb();
    sendHTML();
  });

  // 相容舊路徑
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

  server.on("/servo-a", HTTP_GET, []() {
    triggerServoA(1); // 1 = Web 來源
    sendHTML();
  });

  server.on("/door-open", HTTP_GET, []() {
    doorOpen(1); // 1 = Web 來源
    sendHTML();
  });

  server.on("/door-close", HTTP_GET, []() {
    doorClose(1); // 1 = Web 來源
    sendHTML();
  });

  server.on("/servo-c-left", HTTP_GET, []() {
    servoMoveLeft(1); // 1 = Web 來源
    sendHTML();
  });

  server.on("/servo-c-right", HTTP_GET, []() {
    servoMoveRight(1); // 1 = Web 來源
    sendHTML();
  });

  server.on("/servo-c-test", HTTP_GET, []() {
    servoCTest(1); // 1 = Web 來源（自我測試：90° → 左 → 右 → 90°）
    sendHTML();
  });

  server.on("/servo-c-cal", HTTP_GET, []() {
    servoCCalibration(1); // 1 = Web 來源（脉寬校准：600~2400us 逐段輸出）
    sendHTML();
  });

  server.begin();
  Serial.println("Web Server Started!");
}

void handleWebClient() {
  server.handleClient();
}
