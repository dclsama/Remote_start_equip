#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <Servo.h>

// ==================== 用户配置 ====================
const char* WIFI_SSID     = "YOUR_SSID";
const char* WIFI_PASSWORD = "YOUR_PASSWORD";

const int SERVO_PIN       = 4;      // GPIO4 (D2 on D1 Mini), 舵机信号线
const int REST_ANGLE      = 5;      // 舵机归位角度（远离电源键）
const int PRESS_ANGLE     = 195;    // 舵机按压角度（压在电源键上），行程 120°
const unsigned long HOLD_DURATION = 500;   // 按键保持时长 (ms)
const unsigned long COOLDOWN_MS   = 5000;  // 两次按压最小间隔 (ms)
// ==================================================

Servo pressServo;
ESP8266WebServer server(80);
unsigned long lastPressTime = 0;

// ---------- 内嵌网页 ----------
const char HTML_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>远程开机</title>
<style>
  * { margin:0; padding:0; box-sizing:border-box; }
  body {
    font-family: -apple-system, 'Microsoft YaHei', sans-serif;
    background: #1a1a2e; color: #eee;
    display: flex; justify-content: center; align-items: center;
    min-height: 100vh; padding: 20px;
  }
  .container { text-align: center; max-width: 360px; width: 100%; }
  h1 { font-size: 1.5rem; margin-bottom: 6px; }
  .subtitle { color: #888; font-size: 0.9rem; margin-bottom: 32px; }
  .btn {
    width: 170px; height: 170px; border-radius: 50%; border: none;
    background: #e94560; color: white; font-size: 1.3rem; font-weight: bold;
    cursor: pointer; outline: none;
    box-shadow: 0 0 40px rgba(233,69,96,0.4);
    transition: transform 0.12s, box-shadow 0.12s, background 0.3s;
    -webkit-tap-highlight-color: transparent;
  }
  .btn:active { transform: scale(0.93); box-shadow: 0 0 20px rgba(233,69,96,0.3); }
  .btn:disabled { background: #555; box-shadow: none; cursor: not-allowed; }
  .status { margin-top: 24px; font-size: 0.9rem; color: #888; }
  .status.ready { color: #4ecca3; }
  .status.busy  { color: #e94560; }
  .footer { margin-top: 48px; font-size: 0.75rem; color: #555; }
</style>
</head>
<body>
<div class="container">
  <h1>远程开机控制</h1>
  <p class="subtitle">ESP8266 + MG90S</p>
  <button class="btn" id="pressBtn" onclick="doPress()">开机</button>
  <div class="status" id="status">就绪，等待指令</div>
  <div class="footer" id="ipInfo"></div>
</div>
<script>
const host = window.location.hostname;
document.getElementById('ipInfo').textContent = 'Device: ' + host + '  |  RSSI: --- dBm';

function el(id) { return document.getElementById(id); }

function setStatus(msg, cls) {
  const s = el('status');
  s.textContent = msg;
  s.className = 'status ' + (cls || '');
}

async function doPress() {
  const btn = el('pressBtn');
  btn.disabled = true;
  setStatus('执行中...', 'busy');
  try {
    const r = await fetch('/press');
    const d = await r.json();
    if (d.success) {
      setStatus('按压成功！等待开机...', 'ready');
    } else {
      setStatus('拒绝: ' + d.message, 'busy');
    }
  } catch(e) {
    setStatus('网络错误: ' + e.message, 'busy');
  }
  // 2 秒后查询状态决定是否恢复按钮
  setTimeout(refreshStatus, 2000);
}

async function refreshStatus() {
  try {
    const r = await fetch('/status');
    const s = await r.json();
    el('ipInfo').textContent = 'Device: ' + host + '  |  RSSI: ' + s.rssi + ' dBm';
    if (s.ready) {
      setStatus('就绪，等待指令', 'ready');
      el('pressBtn').disabled = false;
    } else {
      setStatus('冷却中，剩余 ' + s.cooldown_remaining + ' 秒', 'busy');
      el('pressBtn').disabled = true;
      setTimeout(refreshStatus, 1000);
    }
  } catch(e) {
    el('pressBtn').disabled = false;
    setStatus('就绪，等待指令', 'ready');
  }
}

// 页面加载时刷新状态
refreshStatus();
</script>
</body>
</html>
)rawliteral";

// ---------- WiFi 连接 ----------
void connectWiFi() {
  Serial.print("Connecting to WiFi");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println();
    Serial.print("WiFi connected. IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nWiFi connection failed! Restarting...");
    delay(1000);
    ESP.restart();
  }
}

// ---------- 按压处理 ----------
void handlePress() {
  unsigned long elapsed = millis() - lastPressTime;

  if (elapsed < COOLDOWN_MS) {
    unsigned long remaining = (COOLDOWN_MS - elapsed) / 1000;
    server.send(429, "application/json",
      "{\"success\":false,\"message\":\"Cooldown: "
      + String(remaining) + "s remaining\"}");
    return;
  }

  Serial.println("Press triggered");

  pressServo.attach(SERVO_PIN);
  pressServo.write(PRESS_ANGLE);
  delay(HOLD_DURATION);
  pressServo.write(REST_ANGLE);
  delay(300);  // 等待舵机归位
  pressServo.detach();  // 释放舵机，避免抖动和耗电

  lastPressTime = millis();

  server.send(200, "application/json",
    "{\"success\":true,\"message\":\"Button pressed\"}");
  Serial.println("Press completed");
}

// ---------- 状态查询 ----------
void handleStatus() {
  unsigned long elapsed = millis() - lastPressTime;
  bool ready = (elapsed >= COOLDOWN_MS);
  unsigned long remaining = ready ? 0 : (COOLDOWN_MS - elapsed) / 1000;

  server.send(200, "application/json",
    "{\"ready\":" + String(ready ? "true" : "false")
    + ",\"cooldown_remaining\":" + String(remaining)
    + ",\"rssi\":" + String(WiFi.RSSI()) + "}");
}

// ---------- 初始化 ----------
void setup() {
  Serial.begin(115200);
  delay(100);

  // 舵机快速归位后释放，避免上电瞬间乱动
  pressServo.attach(SERVO_PIN);
  pressServo.write(REST_ANGLE);
  delay(300);
  pressServo.detach();

  connectWiFi();

  // mDNS 主机名，之后局域网内可用 http://powerbutton.local 访问
  if (MDNS.begin("powerbutton")) {
    Serial.println("mDNS responder started (powerbutton.local)");
  } else {
    Serial.println("mDNS failed");
  }

  // 注册路由
  server.on("/", HTTP_GET, []() {
    server.send(200, "text/html", HTML_PAGE);
  });
  server.on("/press", HTTP_GET, handlePress);
  server.on("/status", HTTP_GET, handleStatus);

  server.begin();
  Serial.println("HTTP server ready on port 80");
}

// ---------- 主循环 ----------
void loop() {
  server.handleClient();
  MDNS.update();
}
