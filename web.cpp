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

  static String cachedHTML;
  static ControlMode cachedMode = NONE;
  static bool hasCache = false;

  // 快取 key 只含動態狀態（控制來源）；其餘皆為固定內容或編譯期常數。
  if (hasCache && cachedMode == mode && cachedHTML.length() > 0) {
    return cachedHTML;
  }

  String html = R"rawliteral(
<!DOCTYPE html>
<html lang="zh-TW">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0, viewport-fit=cover">
<title>ESP32 雙馬達控制</title>
<style>
* { box-sizing: border-box; }
html, body { margin: 0; padding: 0; height: 100%; overflow: hidden; }
body {
  height: 100vh;
  height: 100dvh;
  font-family: -apple-system, "Segoe UI", Arial, sans-serif;
  background: #eef1f5;
  color: #222;
  display: flex;
  flex-direction: column;
  gap: clamp(3px, 0.8vh, 7px);
  padding: clamp(4px, 1vh, 10px) clamp(6px, 1.6vw, 14px);
  padding-top: calc(clamp(4px, 1vh, 10px) + env(safe-area-inset-top, 0px));
  padding-bottom: calc(clamp(4px, 1vh, 10px) + env(safe-area-inset-bottom, 0px));
  padding-left: calc(clamp(6px, 1.6vw, 14px) + env(safe-area-inset-left, 0px));
  padding-right: calc(clamp(6px, 1.6vw, 14px) + env(safe-area-inset-right, 0px));
}
header { flex: 0 0 auto; text-align: center; }
h1 { margin: 0; font-size: clamp(15px, 2.6vh, 22px); color: #263238; }
.status {
  margin: clamp(2px, 0.5vh, 5px) 0 0;
  font-size: clamp(11px, 1.8vh, 14px);
  color: #455a64;
}
.status b { color: #1565c0; }
.card {
  background: #fff;
  border-radius: 10px;
  padding: clamp(3px, 0.7vh, 7px) clamp(5px, 1.2vw, 10px);
  display: flex;
  flex-direction: column;
  gap: clamp(2px, 0.5vh, 5px);
  box-shadow: 0 1px 3px rgba(0,0,0,.08);
}
.card.dir-card { flex: 3 1 0; min-height: 0; }
.card.elev-card { flex: 2 1 0; min-height: 0; }
.card.mech-card { flex: 3 1 0; min-height: 0; }
.card h2 {
  flex: 0 0 auto;
  margin: 0;
  font-size: clamp(11px, 1.9vh, 15px);
  color: #37474f;
  display: flex;
  align-items: baseline;
  justify-content: space-between;
  gap: 6px;
}
.hint { font-size: clamp(9px, 1.4vh, 12px); color: #78909c; font-weight: normal; }
.grid { flex: 1 1 0; min-height: 0; display: grid; gap: clamp(2px, 0.6vh, 5px); }
.dir, .mech {
  grid-template-columns: repeat(3, minmax(0, 1fr));
  grid-template-rows: repeat(3, minmax(0, 1fr));
}
.elev {
  grid-template-columns: repeat(3, minmax(0, 1fr));
  grid-template-rows: repeat(2, minmax(0, 1fr));
}
a { display: block; height: 100%; min-width: 0; min-height: 0; text-decoration: none; }
button {
  width: 100%;
  height: 100%;
  min-height: 0;
  margin: 0;
  padding: 0 2px;
  border: 0;
  border-radius: 9px;
  font-size: clamp(12px, 2vh, 17px);
  font-weight: 600;
  line-height: 1.1;
  color: #fff;
  background: #43a047;
  cursor: pointer;
  touch-action: manipulation;
}
button:active { filter: brightness(.85); }
button.hold { touch-action: none; -webkit-user-select: none; user-select: none; }
.turn { background: #1e88e5; }
.stop { background: #e53935; }
.goto { background: #00897b; }
.latch { background: #5e35b1; }
.sec { background: #fb8c00; }
:focus-visible { outline: 2px solid #000; outline-offset: -2px; }
</style>
</head>
<body>

<header>
  <h1>ESP32 雙馬達控制</h1>
  <p class="status">控制來源：<b id="mode">%MODE%</b> ｜ 馬達速度：<b>255（固定）</b></p>
</header>

<section class="card dir-card">
  <h2>方向和停止 <span class="hint">按住轉向・放開即停</span></h2>
  <div class="grid dir">
    <span></span>
    <button class="hold" data-cmd="/forward">▲ 前進</button>
    <span></span>
    <button class="hold turn" data-cmd="/left">◀ 左轉</button>
    <a href="/stop"><button class="stop">■ 停止</button></a>
    <button class="hold turn" data-cmd="/right">右轉 ▶</button>
    <span></span>
    <button class="hold" data-cmd="/backward">▼ 後退</button>
    <span></span>
  </div>
</section>

<section class="card elev-card">
  <h2>電梯 <span class="hint">升降按住・塔頂/地板單鍵定位</span></h2>
  <div class="grid elev">
    <button class="hold" data-cmd="/elev-top-hold" data-release="/elev-stop">▲ 上升</button>
    <button class="hold" data-cmd="/elev-floor-hold" data-release="/elev-stop">▼ 下降</button>
    <a href="/elev-stop"><button class="stop">■ 停止</button></a>
    <a href="/elev-top"><button class="goto">塔頂</button></a>
    <a href="/elev-floor"><button class="goto">地板</button></a>
    <a href="/elev-hold"><button class="latch">維持上升</button></a>
  </div>
</section>

<section class="card mech-card">
  <h2>機構與自動序列 <span class="hint">左：伺服 A／堆塔　中：門／送上去　右：伺服 C</span></h2>
  <div class="grid mech">
    <a href="/servo-a"><button class="sec">旋轉 A</button></a>
    <a href="/door-open"><button class="sec">開門</button></a>
    <a href="/servo-c-left"><button class="turn">◀ 左移</button></a>
    <a href="/servo-a-90"><button class="sec">強制 90°</button></a>
    <a href="/door-close"><button class="sec">關門</button></a>
    <a href="/servo-c-right"><button class="turn">右移 ▶</button></a>
    <a href="/stack"><button class="sec">堆塔</button></a>
    <a href="/send-up"><button class="goto">送上去</button></a>
    <a href="/servo-c-90"><button class="turn">強制中間</button></a>
  </div>
</section>

<script>
function updateStatus(html) {
  try {
    var doc = new DOMParser().parseFromString(html, 'text/html');
    var mode = doc.getElementById('mode');
    if (mode) document.getElementById('mode').innerHTML = mode.innerHTML;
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
</script>
</body>
</html>
)rawliteral";

  html.replace("%MODE%", getControlModeName());

  cachedHTML = html;
  cachedMode = mode;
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
