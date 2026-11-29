/*
  MH-ET LIVE (ESP32 MiniKit) サーボ Web コントローラー

  配線:
    サーボ 茶/黒 (GND)    -> GND  (ESP32 と共通GND)
    サーボ 赤    (VCC)    -> 5V (外部電源推奨)
    サーボ 橙/黄 (信号)   -> GPIO18

  Arduino IDE 設定:
    ボード   : "ESP32 Dev Module" (または MH ET LIVE ESP32MiniKit)
    ライブラリ: "ESP32Servo" (ライブラリマネージャーからインストール)

  使い方:
    1. 下の WIFI_SSID / WIFI_PASS を自宅Wi-Fiに書き換える
    2. 書き込み後、シリアルモニタ(115200)に表示されるIPアドレス、
       または http://servo.local/ をブラウザで開く
*/

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ESP32Servo.h>

// ===== 設定 =====
const char* WIFI_SSID = "YOUR_SSID";
const char* WIFI_PASS = "YOUR_PASSWORD";
const int   SERVO_PIN = 18;
const int   SERVO_MIN_US = 500;    // SG90 の場合
const int   SERVO_MAX_US = 2400;
// ================

WebServer server(80);
Servo servo;
int currentAngle = 90;

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="ja">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>サーボコントローラー</title>
<style>
  body{font-family:sans-serif;text-align:center;margin:0;padding:24px;background:#f4f6f8;color:#222}
  h1{font-size:1.3rem}
  .card{max-width:420px;margin:0 auto;background:#fff;border-radius:12px;padding:24px;box-shadow:0 2px 8px rgba(0,0,0,.12)}
  #angle{font-size:3rem;font-weight:bold;margin:8px 0}
  input[type=range]{width:100%;height:36px}
  .btns{display:flex;gap:8px;margin-top:16px}
  button{flex:1;padding:12px;font-size:1rem;border:none;border-radius:8px;background:#2563eb;color:#fff;cursor:pointer}
  button:active{background:#1d4ed8}
  .dial{width:160px;height:80px;margin:0 auto 8px;position:relative;overflow:hidden}
  .dial .arc{width:160px;height:160px;border:4px solid #ccc;border-radius:50%;box-sizing:border-box}
  .needle{position:absolute;left:78px;bottom:0;width:4px;height:72px;background:#e11d48;
          transform-origin:bottom center;transition:transform .15s}
</style>
</head>
<body>
<div class="card">
  <h1>MH-ET LIVE サーボ制御</h1>
  <div class="dial"><div class="arc"></div><div class="needle" id="needle"></div></div>
  <div id="angle">90°</div>
  <input type="range" id="slider" min="0" max="180" value="90">
  <div class="btns">
    <button onclick="setAngle(0)">0°</button>
    <button onclick="setAngle(90)">90°</button>
    <button onclick="setAngle(180)">180°</button>
  </div>
</div>
<script>
const slider=document.getElementById('slider');
const label=document.getElementById('angle');
const needle=document.getElementById('needle');
let busy=false, pending=null;

function show(a){
  label.textContent=a+'°';
  slider.value=a;
  needle.style.transform='rotate('+(a-90)+'deg)';
}
async function send(a){
  if(busy){pending=a;return;}
  busy=true;
  try{ await fetch('/set?angle='+a); }catch(e){}
  busy=false;
  if(pending!==null){const p=pending;pending=null;send(p);}
}
function setAngle(a){ show(a); send(a); }
slider.addEventListener('input',()=>setAngle(parseInt(slider.value)));

fetch('/get').then(r=>r.text()).then(t=>show(parseInt(t))).catch(()=>{});
</script>
</body>
</html>
)rawliteral";

void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleSet() {
  if (!server.hasArg("angle")) {
    server.send(400, "text/plain", "angle required");
    return;
  }
  int a = constrain(server.arg("angle").toInt(), 0, 180);
  currentAngle = a;
  servo.write(a);
  server.send(200, "text/plain", String(a));
}

void handleGet() {
  server.send(200, "text/plain", String(currentAngle));
}

void setup() {
  Serial.begin(115200);

  servo.setPeriodHertz(50);
  servo.attach(SERVO_PIN, SERVO_MIN_US, SERVO_MAX_US);
  servo.write(currentAngle);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Wi-Fi接続中");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.print("IPアドレス: ");
  Serial.println(WiFi.localIP());

  if (MDNS.begin("servo")) {
    Serial.println("http://servo.local/ でもアクセスできます");
  }

  server.on("/", handleRoot);
  server.on("/set", handleSet);
  server.on("/get", handleGet);
  server.begin();
}

void loop() {
  server.handleClient();
}
