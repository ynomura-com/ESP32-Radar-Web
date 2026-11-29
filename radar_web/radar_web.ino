/*
  MH-ET LIVE (ESP32 MiniKit) 近距離レーダー
  サーボ + HC-SR04 超音波距離センサー + Webブラウザー表示

  配線:
    サーボ  GND(茶/黒) -> GND
    サーボ  VCC(赤)    -> 5V (外部電源推奨・GND共通)
    サーボ  信号(橙)   -> GPIO18

    HC-SR04 VCC  -> 5V
    HC-SR04 GND  -> GND
    HC-SR04 TRIG -> GPIO5
    HC-SR04 ECHO -> GPIO19  ※必ず分圧すること (下記)

    ECHO は 5V 出力なので ESP32 (3.3V) を保護するため分圧します:
      ECHO --[1kΩ]--+--[2kΩ]-- GND
                    |
                  GPIO19

  センサーはサーボの先端に固定し、サーボと一緒に首振りさせます。

  ライブラリ: "ESP32Servo"
  ボード    : ESP32 Dev Module
*/

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ESP32Servo.h>

// ===== 設定 =====
const char* WIFI_SSID = "YOUR_SSID";
const char* WIFI_PASS = "YOUR_PASSWORD";

const int SERVO_PIN = 18;
const int TRIG_PIN  = 5;
const int ECHO_PIN  = 19;

const int SERVO_MIN_US = 500;
const int SERVO_MAX_US = 2400;

const int STEP_DEG     = 3;     // 1ステップの角度
const int SETTLE_MS    = 90;    // サーボが動いて安定するまでの待ち時間
const int MAX_CM       = 200;   // 表示する最大距離
const unsigned long ECHO_TIMEOUT_US = 12000; // 約2m相当
// ================

const int N_POINTS = 180 / STEP_DEG + 1;

WebServer server(80);
Servo servo;

int  dist[N_POINTS];       // cm、-1 = 反射なし
int  idx = 0;              // 現在の角度インデックス
int  dir = 1;              // 進行方向
bool running = false;
unsigned long lastStep = 0;

// ---------- 距離測定 ----------
long measureOnce() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  unsigned long us = pulseIn(ECHO_PIN, HIGH, ECHO_TIMEOUT_US);
  if (us == 0) return -1;
  long cm = (long)(us / 58.3);
  if (cm < 2 || cm > MAX_CM) return -1;
  return cm;
}

// 3回測定して中央値を採用
int measureMedian() {
  long v[3];
  for (int i = 0; i < 3; i++) {
    v[i] = measureOnce();
    delay(8);
  }
  for (int i = 0; i < 2; i++)
    for (int j = i + 1; j < 3; j++)
      if (v[j] < v[i]) { long t = v[i]; v[i] = v[j]; v[j] = t; }
  return (int)v[1];
}

// ---------- 走査 ----------
void clearData() {
  for (int i = 0; i < N_POINTS; i++) dist[i] = -1;
}

void radarStep() {
  if (!running) return;
  if (millis() - lastStep < (unsigned long)SETTLE_MS) return;

  // 現在位置で測定
  dist[idx] = measureMedian();

  // 次の角度へ
  idx += dir;
  if (idx >= N_POINTS) { idx = N_POINTS - 2; dir = -1; }
  if (idx < 0)         { idx = 1;            dir = 1;  }
  servo.write(idx * STEP_DEG);
  lastStep = millis();
}

// ---------- HTML ----------
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="ja">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>近距離レーダー</title>
<style>
  body{margin:0;padding:16px;background:#04120a;color:#7CFC9A;font-family:monospace;text-align:center}
  h1{font-size:1.2rem;margin:4px 0 12px}
  canvas{width:100%;max-width:680px;background:#021008;border:1px solid #0f5a2a;border-radius:8px}
  .info{margin:10px 0;font-size:1.1rem}
  .btns{display:flex;gap:12px;justify-content:center;margin-top:8px}
  button{padding:12px 28px;font-size:1.1rem;border:none;border-radius:8px;cursor:pointer;font-family:inherit}
  #start{background:#16a34a;color:#fff}
  #stop{background:#dc2626;color:#fff}
  button:disabled{opacity:.35;cursor:default}
</style>
</head>
<body>
<h1>NEAR-RANGE RADAR</h1>
<canvas id="cv" width="680" height="380"></canvas>
<div class="info">
  状態: <span id="state">停止中</span> ／
  角度: <span id="ang">--</span>° ／
  最短距離: <span id="near">--</span> cm
</div>
<div class="info" style="font-size:.95rem">
  <span style="color:#ff2828">●</span> 50cm未満　
  <span style="color:#ffe100">●</span> 50〜100cm　
  <span style="color:#00c8ff">●</span> 100cm以上
</div>
<div class="btns">
  <button id="start">開始</button>
  <button id="stop" disabled>終了</button>
</div>

<script>
const cv=document.getElementById('cv'), ctx=cv.getContext('2d');
const W=cv.width, H=cv.height, CX=W/2, CY=H-30, R=Math.min(W/2-30,H-60);
let MAX=200, STEP=3, data=[], stamp=[], angle=90, running=false, prevIdx=null;

const $=id=>document.getElementById(id);
$('start').onclick=async()=>{ await fetch('/start'); data=[];stamp=[];prevIdx=null; };
$('stop').onclick =async()=>{ await fetch('/stop'); };

function pt(a,d){
  const r=d/MAX*R, rad=a*Math.PI/180;
  return [CX+r*Math.cos(rad), CY-r*Math.sin(rad)];
}

function drawGrid(){
  ctx.clearRect(0,0,W,H);
  ctx.strokeStyle='#0f5a2a'; ctx.fillStyle='#2f9e57'; ctx.lineWidth=1;
  ctx.font='12px monospace';
  for(let d=50; d<=MAX; d+=50){
    ctx.beginPath(); ctx.arc(CX,CY,d/MAX*R,Math.PI,0); ctx.stroke();
    ctx.fillText(d+'cm', CX+d/MAX*R-34, CY-4);
  }
  for(let a=0;a<=180;a+=30){
    const [x,y]=pt(a,MAX);
    ctx.beginPath(); ctx.moveTo(CX,CY); ctx.lineTo(x,y); ctx.stroke();
    const [lx,ly]=pt(a,MAX*1.07);
    ctx.fillText(a+'°', lx-10, ly+4);
  }
}

// 距離に応じた色: 100cm以上=水色, 50〜100cm=黄色, 50cm未満=赤
function distColor(d,alpha){
  if(d>=100) return 'rgba(0,200,255,'+alpha+')';
  if(d>=50)  return 'rgba(255,225,0,'+alpha+')';
  return 'rgba(255,40,40,'+alpha+')';
}

function render(){
  drawGrid();
  const now=performance.now();
  // 検出点
  for(let i=0;i<data.length;i++){
    const d=data[i]; if(d<0||stamp[i]===undefined) continue;
    const age=now-stamp[i];
    const alpha=Math.max(0.12,1-age/12000);
    const [x,y]=pt(i*STEP,d);
    ctx.fillStyle=distColor(d,alpha);
    ctx.beginPath(); ctx.arc(x,y,5,0,7); ctx.fill();
  }
  // 走査線
  if(running){
    const [x,y]=pt(angle,MAX);
    ctx.strokeStyle='rgba(124,252,154,0.9)'; ctx.lineWidth=2;
    ctx.beginPath(); ctx.moveTo(CX,CY); ctx.lineTo(x,y); ctx.stroke();
    ctx.lineWidth=1;
  }
  requestAnimationFrame(render);
}

async function poll(){
  try{
    const j=await (await fetch('/data')).json();
    MAX=j.max; STEP=j.step; running=!!j.run; angle=j.angle;
    const now=performance.now();
    const idx=Math.round(j.angle/STEP);
    // 前回位置から現在位置までのインデックスを更新時刻として記録
    const from=prevIdx===null?idx:prevIdx;
    const lo=Math.min(from,idx), hi=Math.max(from,idx);
    for(let i=lo;i<=hi;i++) stamp[i]=now;
    prevIdx=idx;
    data=j.d;
    const valid=data.filter(v=>v>=0);
    $('near').textContent=valid.length?Math.min(...valid):'--';
    $('ang').textContent=j.angle;
    $('state').textContent=running?'走査中':'停止中';
    $('start').disabled=running;
    $('stop').disabled=!running;
  }catch(e){}
  setTimeout(poll,100);
}
render(); poll();
</script>
</body>
</html>
)rawliteral";

// ---------- ハンドラ ----------
void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleStart() {
  if (!running) {
    clearData();
    idx = 0;
    dir = 1;
    servo.write(0);
    lastStep = millis() + 300;   // 初期位置への移動待ち
    running = true;
  }
  server.send(200, "text/plain", "started");
}

void handleStop() {
  running = false;
  server.send(200, "text/plain", "stopped");
}

void handleData() {
  String s;
  s.reserve(N_POINTS * 4 + 80);
  s += "{\"run\":";   s += running ? 1 : 0;
  s += ",\"angle\":"; s += idx * STEP_DEG;
  s += ",\"max\":";   s += MAX_CM;
  s += ",\"step\":";  s += STEP_DEG;
  s += ",\"d\":[";
  for (int i = 0; i < N_POINTS; i++) {
    if (i) s += ',';
    s += dist[i];
  }
  s += "]}";
  server.send(200, "application/json", s);
}

void setup() {
  Serial.begin(115200);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);

  clearData();
  servo.setPeriodHertz(50);
  servo.attach(SERVO_PIN, SERVO_MIN_US, SERVO_MAX_US);
  servo.write(90);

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

  if (MDNS.begin("radar")) {
    Serial.println("http://radar.local/ でもアクセスできます");
  }

  server.on("/", handleRoot);
  server.on("/start", handleStart);
  server.on("/stop", handleStop);
  server.on("/data", handleData);
  server.begin();
}

void loop() {
  server.handleClient();
  radarStep();
}
