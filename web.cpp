#include <Arduino.h>
#include <WebServer.h>
#include "config.h"
#include "controller.h"
#include "elevator.h"
#include "servo.h"
#include "door.h"
#include "servo_c.h"
#include "stack.h"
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
.stack-btn, .sendup-btn, .hold-elev-btn, .goto-btn {
  width: 145px;
  height: 55px;
  font-size: 20px;
}
.stack-btn { background: #FF9800; }
.sendup-btn { background: #009688; }
.hold-elev-btn { background: #3F51B5; }
.goto-btn { background: #00796B; }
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
<p style="font-size:14px;color:#555;">
「上升／下降」：按住持續運轉，放開即停止（手動操作後虛擬位置重置為塔頂）。
</p>

<p>
<button class="hold" data-cmd="/elev-top-hold" data-release="/elev-stop">上升</button>
<button class="hold" data-cmd="/elev-floor-hold" data-release="/elev-stop">下降</button>
<a href="/elev-stop"><button class="stop">停止</button></a>
</p>

<p style="font-size:14px;color:#555;">
「塔頂／地板」：按一次即依虛擬位置自動運轉到定位後停止（假設運轉速度穩定）。
</p>
<p>
<a href="/elev-top"><button class="goto-btn">塔頂</button></a>
<a href="/elev-floor"><button class="goto-btn">地板</button></a>
</p>

<p style="font-size:14px;color:#555;">
「電梯維持」：按一次即持續慢速上升，放開按鈕也維持；直到按下「下降」或「停止」才解除。
</p>
<p><a href="/elev-hold"><button class="hold-elev-btn">電梯維持</button></a></p>

<h2>伺服馬達 A（掃把）</h2>

<p>
<a href="/servo-a"><button>旋轉 A</button></a>
<a href="/servo-a-90"><button class="turn">強制 90°</button></a>
</p>
<p style="font-size:14px;color:#555;">
旋轉 A：0° → 130° → 0°（每段 500ms，結束停在 0°）；
強制 90°：移到 90° 後固定，直到再按旋轉。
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
<a href="/servo-c-90"><button class="turn">強制中間</button></a>
<a href="/servo-c-test"><button>左右測試</button></a>
<a href="/servo-c-cal"><button>脉寬校准</button></a>
</p>
<p style="font-size:14px;color:#555;">
左移／右移：移到左右端點角度後，停留 %C_RETURN_MS% ms 自動回到中間角度（%C_FORCE_ANGLE%°）；
強制按鈕：固定在中間角度（%C_FORCE_ANGLE%°），直到下一次指令。
自我測試／脉寬校准為診斷用途，序列結束後亦會自動回中。
</p>

<h2>堆塔（自動序列）</h2>
<p style="font-size:14px;color:#555;">
依序執行：伺服馬達 A 旋轉一次 → 電梯上升 %STACK_UP_MS% ms → 伺服馬達 C 右移
（停留 %STACK_C_MS% ms）→ 電梯下降 %STACK_DOWN_MS% ms → 停止電梯 → 伺服馬達 C 左移。
</p>
<p><a href="/stack"><button class="stack-btn">堆塔</button></a></p>

<h2>送上去（自動序列）</h2>
<p style="font-size:14px;color:#555;">
依序執行：伺服馬達 A 旋轉一次 → 電梯上升 %SENDUP_UP_MS% ms → 停止電梯。
（不執行伺服 C 右移／左移與電梯下降）
</p>
<p><a href="/send-up"><button class="sendup-btn">送上去</button></a></p>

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
// 方向鍵／電梯：按住持續運轉，放開（或中斷）立即停止。
// 預設放開送 /stop（停車輪）；電梯按鈕用 data-release="/elev-stop" 只停電梯，
// 避免放開電梯時誤停 PS4 正在控制的車輪。
var heldCmd = null;
var heldRelease = '/stop';
function releaseHold() {
  if (heldCmd === null) return;
  var release = heldRelease;
  heldCmd = null;
  heldRelease = '/stop';
  sendFetch(release);
}
document.addEventListener('pointerdown', function(e) {
  var b = e.target.closest('button.hold');
  if (!b) return;
  e.preventDefault();
  var cmd = b.getAttribute('data-cmd');
  if (heldCmd === cmd) return;
  heldCmd = cmd;
  heldRelease = b.getAttribute('data-release') || '/stop';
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
  // 以下皆為 config.h 的編譯期常數，非動態狀態，不影響既有 cache key。
  html.replace("%C_RETURN_MS%", String(SERVO_C_RETURN_HOLD_MS));
  html.replace("%C_FORCE_ANGLE%", String(SERVO_C_FORCE_ANGLE));
  html.replace("%STACK_UP_MS%", String(STACK_ELEVATOR_UP_MS));
  html.replace("%STACK_C_MS%", String(STACK_SERVO_C_HOLD_MS));
  html.replace("%STACK_DOWN_MS%", String(STACK_ELEVATOR_DOWN_MS));
  html.replace("%SENDUP_UP_MS%", String(STACK_ELEVATOR_UP_MS));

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

  // 電梯「上升／下降」按住持續：與車輪的 hold 按鈕共用同一套 pointerdown / pointerup 機制。
  // pointerdown 送出一次指令讓馬達持續運轉；放開時通用的 releaseHold() 會送
  // /elev-stop，其中的 elevatorStop() 負責停止電梯（同車輪放開即停）。
  // 手動升降一律先把虛擬位置重置為塔頂（假設操作者已手動回到塔頂）。
  server.on("/elev-top-hold", HTTP_GET, []() {
    elevatorResetVirtualPositionToTop();
    elevatorWebHoldUp();
    sendHTML();
  });

  server.on("/elev-floor-hold", HTTP_GET, []() {
    elevatorResetVirtualPositionToTop();
    elevatorWebHoldDown();
    sendHTML();
  });

  server.on("/elev-stop", HTTP_GET, []() {
    elevatorStop();
    sendHTML();
  });

  // 「塔頂／地板」：依虛擬位置自動運轉到定位後停止（非阻塞，由 updateElevator() 推進）。
  server.on("/elev-top", HTTP_GET, []() {
    elevatorMoveToTop();
    sendHTML();
  });

  server.on("/elev-floor", HTTP_GET, []() {
    elevatorMoveToFloor();
    sendHTML();
  });

  // 「電梯維持」：按一次即閂鎖慢速上升，放開按鈕也不停；
  // 直到按「下降」（elevatorWebHoldDown）或「停止」（elevatorStop）才解除。
  // 同屬手動升降，先把虛擬位置重置為塔頂。
  server.on("/elev-hold", HTTP_GET, []() {
    elevatorResetVirtualPositionToTop();
    elevatorWebHoldLatch();
    sendHTML();
  });

  server.on("/servo-a", HTTP_GET, []() {
    triggerServoA(1); // 1 = Web 來源（旋轉序列 0° → 130° → 0°）
    sendHTML();
  });

  server.on("/servo-a-90", HTTP_GET, []() {
    forceServoA90(1); // 1 = Web 來源（移到 90° 並固定）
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

  server.on("/servo-c-90", HTTP_GET, []() {
    forceServoC90(1); // 1 = Web 來源（移到 SERVO_C_FORCE_ANGLE 並固定）
    sendHTML();
  });

  server.on("/servo-c-test", HTTP_GET, []() {
    servoCTest(1); // 1 = Web 來源（自我測試：90° → 左 → 右 → SERVO_C_FORCE_ANGLE）
    sendHTML();
  });

  server.on("/servo-c-cal", HTTP_GET, []() {
    servoCCalibration(1); // 1 = Web 來源（脉寬校准：600~2400us 逐段輸出）
    sendHTML();
  });

  server.on("/stack", HTTP_GET, []() {
    stackStart(1); // 1 = Web 來源（完整五步驟，由 updateStack() 逐步推進）
    sendHTML();
  });

  server.on("/send-up", HTTP_GET, []() {
    // 1 = Web 來源；只做伺服 A 旋轉 + 電梯上升，上升結束即停止電梯。
    stackStart(1, STACK_MODE_UP_ONLY);
    sendHTML();
  });

  server.begin();
  Serial.println("Web Server Started!");
}

void handleWebClient() {
  server.handleClient();
}
