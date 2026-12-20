/*
  =====================================================================
   RC Tamiya CT 32 T  -  ESP32 Wi-Fi (AP mode) 4WD tank-steer RC car
  =====================================================================
   Board  : ESP32 Dev Module (ESP-WROOM-32, 30-pin DevKit)
   Core   : "esp32 by Espressif Systems"  (works on core 2.x and 3.x)
   Libs   : none extra - only WiFi.h and WebServer.h that ship with the core

   Wi-Fi  : SSID "RC Tamiya CT 32 T", open (no password)
   Web UI : http://10.10.10.10
            Always landscape: analog stick on the left, speed sliders and
            Smooth / 4-way mode on the right. If the phone is held upright
            the page rotates itself, so just turn the phone sideways.
            Smooth = diagonals make curved turns; 4-way = straight or spin only.
            Hold TURBO for full forward/reverse power (spins are not boosted).

   DRIVE (one TB6612FNG, 2 channels):
     Channel A -> both LEFT  motors in parallel
     Channel B -> both RIGHT motors in parallel

     Forward : left  FWD , right FWD
     Reverse : left  REV , right REV
     Right   : left  FWD , right REV   (spin on the spot)
     Left    : left  REV , right FWD

   Speed ramps up smoothly from standstill (ACCEL_TIME_MS) and ramps
   down faster when you release (DECEL_TIME_MS). If the phone stops
   talking for FAILSAFE_MS the car stops by itself.

   Blue LED (GPIO2): blinking = waiting for a phone, steady = phone connected.

   WIRING (ESP32 GPIO -> TB6612FNG)
     GPIO25 -> PWMA        GPIO23 -> PWMB
     GPIO26 -> AIN1        GPIO22 -> BIN1
     GPIO27 -> AIN2        GPIO21 -> BIN2
     GPIO19 -> STBY
     3V3    -> VCC         GND    -> GND (all grounds common)
     MT3608 VOUT+ (5.0 V) -> VM and ESP32 VIN
     A01/A02 -> left motors (front + rear in parallel)
     B01/B02 -> right motors (front + rear in parallel)

   Optional battery monitor:
     TP4056 OUT+ --[100k]--+--[100k]-- GND
                           |
                        GPIO34
  =====================================================================
*/

#include <WiFi.h>
#include <WebServer.h>

// ------------------------- User settings ----------------------------
const char *AP_SSID = "RC Tamiya CT 32 T";
const char *AP_PASS = NULL;                 // NULL = open network
const IPAddress AP_IP(10, 10, 10, 10);
const IPAddress AP_MASK(255, 255, 255, 0);
const int AP_CHANNEL = 6;

// TB6612FNG pins
const int PIN_PWMA = 25;   // left side speed
const int PIN_AIN1 = 26;
const int PIN_AIN2 = 27;
const int PIN_PWMB = 23;   // right side speed
const int PIN_BIN1 = 22;
const int PIN_BIN2 = 21;
const int PIN_STBY = 19;

const int PIN_LED  = 2;    // on-board blue LED
const uint32_t LED_BLINK_MS = 500;  // blink speed while no phone is connected

// Flip to true if a side runs backwards (or just swap its motor wires)
const bool LEFT_INVERT  = false;
const bool RIGHT_INVERT = false;

// PWM
const uint32_t PWM_FREQ = 20000;  // 20 kHz = no audible motor whine
const uint8_t  PWM_BITS = 8;      // duty 0..255

// Minimum duty that actually makes the BO motors turn. The ramp starts
// here instead of 0 so there is no "dead" time at the start of the ramp.
const int MIN_DUTY = 70;

// Ramp timing
const uint32_t ACCEL_TIME_MS = 500;   // 0 -> full speed (shorter = punchier start, more current)
const uint32_t DECEL_TIME_MS = 250;   // full speed -> 0 (release / reverse)
const uint32_t RAMP_TICK_MS  = 10;

// Stop if no command arrives for this long (phone locked, out of range...)
const uint32_t FAILSAFE_MS = 600;

// Battery monitor (set to false if the divider is not fitted)
const bool  BATTERY_MONITOR = true;
const int   PIN_VBAT        = 34;     // ADC1 pin (works while Wi-Fi is on)
const float VBAT_DIVIDER    = 2.0f;   // 100k / 100k
const float VBAT_CAL        = 1.00f;  // fine-tune: multimeter volts / page volts
const float VBAT_LOAD_COMP  = 0.06f;  // volts the cell sags under the ESP32 + Wi-Fi load (measured)
const bool  VBAT_LOG        = true;   // print the battery reading on Serial every 5 s
const uint32_t VBAT_REST_MS = 3000;   // measure only after the motors stopped this long
const float VBAT_SMOOTH_S   = 20.0f;  // averaging time (seconds) of the voltage
const int   VBAT_PCT_STEP   = 5;      // show % in steps of 5
const int   VBAT_RISE_PCT   = 10;     // % only goes back up after rising this much (charging)
// --------------------------------------------------------------------

WebServer server(80);

float targetL = 0, targetR = 0;     // -255 .. 255 requested by phone
float currentL = 0, currentR = 0;   // -255 .. 255 after ramp
uint32_t lastCmdMs = 0;
uint32_t lastRampMs = 0;
uint32_t lastBattMs = 0;
uint32_t lastBlinkMs = 0;
bool clientConnected = false;
bool ledState = false;
float vbat = 0;                     // smoothed resting battery voltage
int battPct = -1;                   // % shown on the phone (-1 = no reading yet)
uint32_t lastMotionMs = 0;          // last time any motor was turning
const uint32_t BATT_INTERVAL_MS = 500;

// ---------------------------- PWM helpers ---------------------------
// Arduino-ESP32 core 3.x changed the LEDC API; support both.
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  void pwmSetup(int pin, int /*channel*/) { ledcAttach(pin, PWM_FREQ, PWM_BITS); }
  void pwmWrite(int pin, int /*channel*/, uint32_t duty) { ledcWrite(pin, duty); }
#else
  void pwmSetup(int pin, int channel) { ledcSetup(channel, PWM_FREQ, PWM_BITS); ledcAttachPin(pin, channel); }
  void pwmWrite(int /*pin*/, int channel, uint32_t duty) { ledcWrite(channel, duty); }
#endif

const int CH_A = 0;
const int CH_B = 1;

// value: -255 .. 255
void driveSide(int pwmPin, int ch, int in1, int in2, float value, bool invert) {
  if (invert) value = -value;
  int mag = (int)fabsf(value);
  if (mag < 1) {                       // stopped: coast
    digitalWrite(in1, LOW);
    digitalWrite(in2, LOW);
    pwmWrite(pwmPin, ch, 0);
    return;
  }
  int duty = map(mag, 1, 255, MIN_DUTY, 255);
  duty = constrain(duty, 0, 255);
  digitalWrite(in1, value > 0 ? HIGH : LOW);
  digitalWrite(in2, value > 0 ? LOW : HIGH);
  pwmWrite(pwmPin, ch, duty);
}

void applyMotors() {
  driveSide(PIN_PWMA, CH_A, PIN_AIN1, PIN_AIN2, currentL, LEFT_INVERT);
  driveSide(PIN_PWMB, CH_B, PIN_BIN1, PIN_BIN2, currentR, RIGHT_INVERT);
}

// --------------------------------- Ramp -----------------------------
float rampToward(float cur, float tgt) {
  const float accelStep = 255.0f * RAMP_TICK_MS / ACCEL_TIME_MS;
  const float decelStep = 255.0f * RAMP_TICK_MS / DECEL_TIME_MS;

  // Reversing direction: brake to zero first, then ramp up the other way
  if (cur * tgt < 0) {
    if (cur > 0) cur = fmaxf(cur - decelStep, 0.0f);
    else         cur = fminf(cur + decelStep, 0.0f);
    return cur;
  }

  // Same direction (or from standstill): bigger = accelerate, smaller = slow down
  float step = (fabsf(tgt) > fabsf(cur)) ? accelStep : decelStep;
  if (cur < tgt)      cur = fminf(cur + step, tgt);
  else if (cur > tgt) cur = fmaxf(cur - step, tgt);
  return cur;
}

// ----------------------------- Battery ------------------------------
// Why the reading is handled this way:
//  - The battery voltage sags 0.1-0.3 V while the motors pull current and
//    recovers when they stop, so it is only measured when the car has been
//    standing still for VBAT_REST_MS. While driving the last value is kept.
//  - Each measurement takes 32 ADC samples, throws away the 8 lowest and
//    8 highest (Wi-Fi / PWM noise spikes) and averages the rest.
//  - Even standing still the ESP32 + Wi-Fi draw ~0.2 A from the cell through
//    the MT3608, which pulls it ~0.06 V below its no-load voltage (measured:
//    4.19 V before Wi-Fi starts, 4.15 V after). The % table is for a cell
//    with no load, so VBAT_LOAD_COMP is added back before the lookup -
//    otherwise a full 4.20 V cell reads ~4.12 V and shows only 85-90 %.
//  - The voltage is then averaged over about VBAT_SMOOTH_S seconds.
//  - % comes from a LiPo discharge table (not a straight line), is rounded
//    to VBAT_PCT_STEP and only goes down - unless it rises by VBAT_RISE_PCT
//    or more (battery being charged).

float sampleBattery() {
  const int N = 32;
  uint32_t s[N];
  for (int i = 0; i < N; i++) s[i] = analogReadMilliVolts(PIN_VBAT);
  for (int i = 1; i < N; i++) {                 // insertion sort
    uint32_t k = s[i]; int j = i - 1;
    while (j >= 0 && s[j] > k) { s[j + 1] = s[j]; j--; }
    s[j + 1] = k;
  }
  uint32_t sum = 0;
  for (int i = N / 4; i < N - N / 4; i++) sum += s[i];   // middle half
  return (sum / (float)(N / 2)) / 1000.0f * VBAT_DIVIDER * VBAT_CAL;
}

// Resting voltage -> % for a single-cell LiPo
float lipoPercent(float v) {
  static const float V[] = {3.27f, 3.61f, 3.69f, 3.71f, 3.73f, 3.75f, 3.77f, 3.79f, 3.80f, 3.82f, 3.84f,
                            3.85f, 3.87f, 3.91f, 3.95f, 3.98f, 4.02f, 4.08f, 4.11f, 4.15f, 4.20f};
  const int n = sizeof(V) / sizeof(V[0]);       // 21 points = 0, 5, 10 ... 100 %
  if (v <= V[0])     return 0;
  if (v >= V[n - 1]) return 100;
  for (int i = 1; i < n; i++) {
    if (v < V[i]) return (i - 1) * 5.0f + 5.0f * (v - V[i - 1]) / (V[i] - V[i - 1]);
  }
  return 100;
}

void updateBattery(bool force) {
  if (!BATTERY_MONITOR) return;
  if (!force && millis() - lastMotionMs < VBAT_REST_MS) return;   // driving: hold value

  if (vbat == 0) {                                                 // first reading: extra careful
    float sum = 0;
    for (int i = 0; i < 8; i++) sum += sampleBattery();
    vbat = sum / 8;
  } else {
    vbat += (sampleBattery() - vbat) * (BATT_INTERVAL_MS / 1000.0f) / VBAT_SMOOTH_S;
  }

  int p = (int)(lipoPercent(vbat + VBAT_LOAD_COMP) / VBAT_PCT_STEP + 0.5f) * VBAT_PCT_STEP;
  if (battPct < 0 || p < battPct || p >= battPct + VBAT_RISE_PCT) battPct = p;
}

// ------------------------------ Web page ----------------------------
const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no,viewport-fit=cover">
<meta name="theme-color" content="#111418">
<title>RC Tamiya CT 32 T</title>
<style>
  *{box-sizing:border-box;-webkit-tap-highlight-color:transparent;user-select:none;-webkit-user-select:none}
  html,body{margin:0;height:100%;background:#111418;color:#e8eaed;font-family:system-ui,-apple-system,Segoe UI,Roboto,sans-serif;touch-action:none;overscroll-behavior:none;overflow:hidden}
  /* Always landscape. --W/--H = the UI's own width/height.
     Phone held sideways: normal page. Phone held upright: the whole UI is
     rotated 90deg so it is still landscape - just turn the phone. */
  :root{--W:100vw;--H:100vh}
  @supports (height:100dvh){:root{--H:100dvh}}
  .app{position:fixed;left:0;top:0;width:var(--W);height:var(--H);display:grid;gap:10px;
       padding:max(10px,env(safe-area-inset-top)) max(14px,env(safe-area-inset-right)) max(10px,env(safe-area-inset-bottom)) max(14px,env(safe-area-inset-left));
       grid-template-areas:"drive head" "drive panel";grid-template-columns:minmax(0,1.05fr) minmax(0,1fr);grid-template-rows:auto 1fr;
       column-gap:24px;align-items:center;justify-items:center}
  @media (orientation:portrait){
    :root{--W:100vh;--H:100vw}
    @supports (height:100dvh){:root{--W:100dvh}}
    .app{transform-origin:0 0;transform:rotate(90deg) translateY(-100%);
         padding:10px max(14px,env(safe-area-inset-bottom)) 10px max(14px,env(safe-area-inset-top))}
  }
  header{grid-area:head;width:100%;max-width:440px;display:flex;justify-content:space-between;align-items:center;gap:10px}
  h1{font-size:17px;margin:0;font-weight:600;letter-spacing:.3px;white-space:nowrap}
  .st{display:flex;gap:12px;font-size:13px;color:#9aa0a6;align-items:center;white-space:nowrap}
  .dot{width:10px;height:10px;border-radius:50%;background:#d93025;display:inline-block;margin-right:5px;vertical-align:-1px}
  .dot.ok{background:#1e8e3e}
  .bat{display:inline-flex;align-items:center;gap:6px}
  .bico{position:relative;width:26px;height:13px;border:2px solid #9aa0a6;border-radius:3px;box-sizing:border-box}
  .bico::after{content:"";position:absolute;right:-5px;top:2px;width:3px;height:5px;border-radius:0 2px 2px 0;background:#9aa0a6}
  .bfill{position:absolute;left:1px;top:1px;bottom:1px;width:0;border-radius:1px;background:#1e8e3e;transition:width .4s,background .4s}

  /* ---------- analog stick ---------- */
  .drive{grid-area:drive;display:flex;align-items:center;justify-content:center;width:100%;min-height:0}
  .wrap{--s:min(calc(var(--W) * .44),calc(var(--H) - 110px));position:relative;width:calc(var(--s) + 76px);height:calc(var(--s) + 76px);display:flex;align-items:center;justify-content:center}
  .base{position:relative;width:var(--s);height:var(--s);border-radius:50%;touch-action:none;
        background:radial-gradient(circle at 50% 38%,#2a2f37 0%,#1a1d22 62%,#14171b 100%);
        box-shadow:inset 0 8px 22px rgba(0,0,0,.65),inset 0 -2px 6px rgba(255,255,255,.04),0 0 0 9px #1a1e23,0 0 0 10px #2b3038,0 14px 30px rgba(0,0,0,.45)}
  .base::after{content:"";position:absolute;inset:18%;border-radius:50%;border:1px dashed rgba(255,255,255,.06)}
  .knob{position:absolute;left:50%;top:50%;width:46%;height:46%;border-radius:50%;transform:translate(-50%,-50%);
        background:radial-gradient(circle at 50% 30%,#5a626d 0%,#3a4049 45%,#2a2f36 100%);
        box-shadow:0 12px 22px rgba(0,0,0,.6),0 2px 0 rgba(0,0,0,.4),inset 0 2px 2px rgba(255,255,255,.14),inset 0 -6px 10px rgba(0,0,0,.35);
        transition:transform .18s cubic-bezier(.3,1.6,.5,1);pointer-events:none}
  .knob.drag{transition:none}
  .knob::before{content:"";position:absolute;inset:16%;border-radius:50%;
        background:radial-gradient(circle at 50% 35%,#4d545e,#353b43);box-shadow:inset 0 2px 4px rgba(0,0,0,.45)}
  .knob i{position:absolute;width:6px;height:6px;margin:-3px;border-radius:50%;background:#1d2126;box-shadow:inset 0 1px 1px rgba(0,0,0,.7),0 1px 0 rgba(255,255,255,.08)}
  .knob i:nth-child(1){left:50%;top:30%}.knob i:nth-child(2){left:50%;top:70%}
  .knob i:nth-child(3){left:30%;top:50%}.knob i:nth-child(4){left:70%;top:50%}
  .chev{position:absolute;width:26px;height:26px;color:#4a5058;transition:color .1s,filter .1s}
  .chev.on{color:#f29900;filter:drop-shadow(0 0 6px rgba(242,153,0,.7))}
  .chev svg{width:100%;height:100%}
  .cu{top:0;left:50%;margin-left:-13px}.cd{bottom:0;left:50%;margin-left:-13px;transform:rotate(180deg)}
  .cl{left:0;top:50%;margin-top:-13px;transform:rotate(-90deg)}.cr{right:0;top:50%;margin-top:-13px;transform:rotate(90deg)}

  /* ---------- side panel ---------- */
  .panel{grid-area:panel;width:100%;max-width:440px;display:flex;flex-direction:column;gap:10px}
  .row{display:flex;gap:12px;align-items:stretch}
  .bars{display:flex;gap:10px;align-items:center;background:#1a1e23;border-radius:14px;padding:8px 12px}
  .bar{position:relative;width:12px;height:64px;border-radius:6px;background:#262b31;overflow:hidden}
  .bar::after{content:"";position:absolute;left:0;right:0;top:50%;height:1px;background:#3a4048}
  .fill{position:absolute;left:0;right:0;border-radius:6px;background:#f29900;transition:height .08s,top .08s}
  .fill.rev{background:#4c8df6}
  .bl{font-size:11px;color:#9aa0a6;text-align:center;margin-top:4px}
  .seg{flex:1;display:flex;background:#1a1e23;border-radius:14px;padding:4px;gap:4px}
  .seg button{flex:1;border:0;border-radius:10px;background:transparent;color:#9aa0a6;font:600 14px system-ui,sans-serif;padding:8px 4px}
  .seg button.on{background:#2f353d;color:#f29900;box-shadow:0 2px 0 #14171b}
  .seg small{display:block;font-weight:400;font-size:11px;color:#6f757c;margin-top:2px}
  .sl label{display:flex;justify-content:space-between;font-size:14px;color:#9aa0a6;margin-bottom:2px}
  .sl b{color:#e8eaed}
  input[type=range]{width:100%;height:30px;margin:0;accent-color:#f29900;touch-action:none}
  .hint{font-size:12px;color:#5f6368;text-align:center}
  .turbo{width:100%;height:54px;border:0;border-radius:16px;touch-action:none;
         background:#2a2f36;color:#f29900;font:800 18px system-ui,sans-serif;letter-spacing:3px;
         box-shadow:0 4px 0 #1a1d21;transition:transform .05s,background .05s,box-shadow .05s}
  .turbo small{display:block;font-size:10px;font-weight:500;letter-spacing:.5px;color:#7b8189;margin-top:1px}
  .turbo.on{background:#f29900;color:#111;transform:translateY(3px);box-shadow:0 1px 0 #1a1d21,0 0 18px rgba(242,153,0,.55)}
  .turbo.on small{color:#3a2a00}
  header{align-self:end}
  .panel{align-self:start}
  .fs{border:0;background:#1a1e23;color:#9aa0a6;border-radius:8px;width:30px;height:26px;font-size:15px;line-height:1;display:none}
</style>
</head>
<body>
<div class="app">
  <header>
    <h1>RC Tamiya CT 32 T</h1>
    <div class="st"><span><span id="dot" class="dot"></span><span id="cs">offline</span></span><span class="bat"><span class="bico"><span class="bfill" id="bf"></span></span><span id="bat">--</span></span><button class="fs" id="fs" title="Full screen">&#x26F6;</button></div>
  </header>

  <section class="drive">
    <div class="wrap">
      <span class="chev cu" id="cu"><svg viewBox="0 0 24 24"><path d="M5 15l7-7 7 7" fill="none" stroke="currentColor" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"/></svg></span>
      <span class="chev cd" id="cd"><svg viewBox="0 0 24 24"><path d="M5 15l7-7 7 7" fill="none" stroke="currentColor" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"/></svg></span>
      <span class="chev cl" id="cl"><svg viewBox="0 0 24 24"><path d="M5 15l7-7 7 7" fill="none" stroke="currentColor" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"/></svg></span>
      <span class="chev cr" id="cr"><svg viewBox="0 0 24 24"><path d="M5 15l7-7 7 7" fill="none" stroke="currentColor" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"/></svg></span>
      <div class="base" id="base"><div class="knob" id="knob"><i></i><i></i><i></i><i></i></div></div>
    </div>
  </section>

  <section class="panel">
    <div class="row">
      <div class="bars">
        <div><div class="bar"><div class="fill" id="fl"></div></div><div class="bl">L</div></div>
        <div><div class="bar"><div class="fill" id="fr"></div></div><div class="bl">R</div></div>
      </div>
      <div class="seg" id="mode">
        <button data-m="smooth">Smooth<small>curves + spins</small></button>
        <button data-m="4way">4-way<small>straight / spin</small></button>
      </div>
    </div>
    <div class="sl"><label>Drive speed <b id="dv">80%</b></label><input id="drive" type="range" min="20" max="100" value="80"></div>
    <div class="sl"><label>Turn speed <b id="tv">60%</b></label><input id="turn" type="range" min="20" max="100" value="60"></div>
    <button class="turbo" id="turbo">TURBO<small>hold for full speed</small></button>
    <div class="hint">Drag the stick &middot; let go to stop &middot; keys: arrows / WASD, Shift = turbo</div>
  </section>
</div>

<script>
const $=id=>document.getElementById(id);
const base=$('base'), knob=$('knob'), drive=$('drive'), turn=$('turn');
const DEADZONE=0.12;
const rotated=matchMedia('(orientation: portrait)');   // true = UI drawn rotated 90deg
rotated.addEventListener('change',()=>release());

// Full-screen + landscape lock where the browser allows it (Android Chrome).
// iPhone Safari has no full-screen for pages; the rotated layout covers it.
const fsBtn=$('fs'), de=document.documentElement;
if(de.requestFullscreen){
  fsBtn.style.display='inline-block';
  fsBtn.addEventListener('click',async()=>{
    try{
      if(document.fullscreenElement){ await document.exitFullscreen(); return; }
      await de.requestFullscreen({navigationUI:'hide'});
      if(screen.orientation&&screen.orientation.lock) await screen.orientation.lock('landscape');
    }catch(e){}
  });
}
let sx=0, sy=0, dragId=null;                 // stick position -1..1 (y up = +)
let mode=localStorage.mode||'smooth', turbo=false;
let busy=false, pending=false, lastSend=0, fails=0, sentL=0, sentR=0;
drive.value=localStorage.drive||80; turn.value=localStorage.turn||60;

// ---------- stick ----------
function placeKnob(dx,dy){ knob.style.transform=`translate(calc(-50% + ${dx}px), calc(-50% + ${dy}px))`; }
function moveStick(e){
  const r=base.getBoundingClientRect(), max=r.width*0.30;
  let dx=e.clientX-(r.left+r.width/2), dy=e.clientY-(r.top+r.height/2);
  if(rotated.matches){ const t=dx; dx=dy; dy=-t; }   // screen -> rotated UI coordinates
  const d=Math.hypot(dx,dy); if(d>max){ dx*=max/d; dy*=max/d; }
  placeKnob(dx,dy); sx=dx/max; sy=-dy/max; update();
}
function release(){ dragId=null; knob.classList.remove('drag'); placeKnob(0,0); sx=sy=0; update(); }
base.addEventListener('pointerdown',e=>{ e.preventDefault(); dragId=e.pointerId; knob.classList.add('drag'); moveStick(e); try{ base.setPointerCapture(dragId); }catch(_){} });
base.addEventListener('pointermove',e=>{ if(e.pointerId===dragId) moveStick(e); });
['pointerup','pointercancel','lostpointercapture'].forEach(t=>base.addEventListener(t,e=>{ if(e.pointerId===dragId) release(); }));

// ---------- stick -> left/right motor levels ----------
function levels(){
  let x=sx, y=sy, m=Math.hypot(x,y);
  if(m<DEADZONE) return [0,0];
  const k=Math.min(1,(m-DEADZONE)/(1-DEADZONE))/m; x*=k; y*=k;   // rescale past deadzone
  if(mode==='4way'){ const a=Math.hypot(x,y); if(Math.abs(x)>Math.abs(y)){x=Math.sign(x)*a;y=0}else{y=Math.sign(y)*a;x=0} }
  const D=turbo?255:drive.value*2.55, T=turn.value*2.55;   // turbo = full forward/reverse power
  let l=y*D + x*T, r=y*D - x*T;            // push right: left fwd, right rev (spin)
  const peak=Math.max(Math.abs(l),Math.abs(r)), cap=Math.max(D,T);
  if(peak>cap){ l*=cap/peak; r*=cap/peak; }
  return [Math.round(l),Math.round(r)];
}

function update(){
  const [l,r]=levels();
  $('cu').classList.toggle('on',sy> .35); $('cd').classList.toggle('on',sy<-.35);
  $('cr').classList.toggle('on',sx> .35); $('cl').classList.toggle('on',sx<-.35);
  bar($('fl'),l); bar($('fr'),r);
  if(l!==sentL||r!==sentR) send(true);
}
function bar(el,v){ const h=Math.abs(v)/255*50; el.style.height=h+'%'; el.style.top=(v>=0?50-h:50)+'%'; el.classList.toggle('rev',v<0); }

// ---------- network ----------
async function send(force){
  if(busy){ if(force) pending=true; return; }
  busy=true; lastSend=Date.now();
  const [l,r]=levels(); sentL=l; sentR=r;
  const ctl=new AbortController(), to=setTimeout(()=>ctl.abort(),500);
  try{
    const j=await (await fetch(`/cmd?l=${l}&r=${r}`,{signal:ctl.signal,cache:'no-store'})).json();
    fails=0; online(true);
    showBat(j.v,j.p);
  }catch(e){ if(++fails>2) online(false); }
  clearTimeout(to); busy=false;
  if(pending){ pending=false; send(true); }
}
function showBat(v,p){
  const ok=v>2.5&&p>=0, f=$('bf');
  $('bat').textContent = ok ? `${p}% (${v.toFixed(2)}V)` : 'n/a';
  f.style.width = ok ? `calc((100% - 2px) * ${p/100})` : '0';
  f.style.background = p>50 ? '#1e8e3e' : p>20 ? '#f29900' : '#d93025';
}
function online(ok){ $('dot').classList.toggle('ok',ok); $('cs').textContent=ok?'connected':'offline'; }
setInterval(()=>{ const moving=sentL||sentR; if(Date.now()-lastSend>=(moving?120:1000)) send(false); },40);

// ---------- settings ----------
function setMode(m){ mode=m; localStorage.mode=m; document.querySelectorAll('#mode button').forEach(b=>b.classList.toggle('on',b.dataset.m===m)); update(); }
document.querySelectorAll('#mode button').forEach(b=>b.addEventListener('click',()=>setMode(b.dataset.m)));
const sliders=()=>{ $('dv').textContent=drive.value+'%'; $('tv').textContent=turn.value+'%'; localStorage.drive=drive.value; localStorage.turn=turn.value; update(); };
drive.addEventListener('input',sliders); turn.addEventListener('input',sliders);

// ---------- keyboard (laptop testing) ----------
const held=new Set(), KX={ArrowLeft:-1,a:-1,ArrowRight:1,d:1}, KY={ArrowUp:1,w:1,ArrowDown:-1,s:-1};
function keys(){ if(dragId!==null) return; let x=0,y=0; held.forEach(k=>{x+=KX[k]||0;y+=KY[k]||0});
  sx=Math.max(-1,Math.min(1,x)); sy=Math.max(-1,Math.min(1,y)); const max=base.offsetWidth*0.30;
  placeKnob(sx*max*(y&&x?0.707:1), -sy*max*(y&&x?0.707:1)); update(); }
document.addEventListener('keydown',e=>{ if(e.key==='Shift'&&!e.repeat){ setTurbo(true); return; } if((e.key in KX||e.key in KY)&&!e.repeat){ e.preventDefault(); held.add(e.key); keys(); } });
document.addEventListener('keyup',e=>{ if(e.key==='Shift'){ setTurbo(false); return; } if(held.delete(e.key)) keys(); });

// ---------- turbo: hold for full drive power ----------
const tb=$('turbo');
function setTurbo(on){ if(turbo===on) return; turbo=on; tb.classList.toggle('on',on); update(); }
tb.addEventListener('pointerdown',e=>{ e.preventDefault(); setTurbo(true); try{ tb.setPointerCapture(e.pointerId); }catch(_){} });
['pointerup','pointercancel','lostpointercapture'].forEach(t=>tb.addEventListener(t,()=>setTurbo(false)));
tb.addEventListener('contextmenu',e=>e.preventDefault());

// Stop when the page is hidden (phone locked, app switched)
document.addEventListener('visibilitychange',()=>{ if(document.hidden){ held.clear(); setTurbo(false); release(); } });
window.addEventListener('blur',()=>{ held.clear(); setTurbo(false); release(); });

setMode(mode); sliders(); send(true);
</script>
</body>
</html>
)rawliteral";

// ----------------------------- HTTP handlers ------------------------
void handleRoot() {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html", INDEX_HTML);
}

void handleCmd() {
  if (server.hasArg("l") && server.hasArg("r")) {
    targetL = constrain(server.arg("l").toInt(), -255, 255);
    targetR = constrain(server.arg("r").toInt(), -255, 255);
    lastCmdMs = millis();
  }
  char json[64];
  snprintf(json, sizeof(json), "{\"v\":%.2f,\"p\":%d}",
           BATTERY_MONITOR ? vbat : 0.0f, BATTERY_MONITOR ? battPct : -1);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

void handleNotFound() {
  // Any other URL -> back to the controller page
  server.sendHeader("Location", "http://10.10.10.10/", true);
  server.send(302, "text/plain", "");
}

// --------------------------------- Setup ----------------------------
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nRC Tamiya CT 32 T starting...");

  pinMode(PIN_AIN1, OUTPUT); pinMode(PIN_AIN2, OUTPUT);
  pinMode(PIN_BIN1, OUTPUT); pinMode(PIN_BIN2, OUTPUT);
  pinMode(PIN_STBY, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_STBY, LOW);
  digitalWrite(PIN_LED, LOW);

  pwmSetup(PIN_PWMA, CH_A);
  pwmSetup(PIN_PWMB, CH_B);
  applyMotors();                       // everything off
  digitalWrite(PIN_STBY, HIGH);        // enable driver

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS, AP_CHANNEL);
  delay(100);
  WiFi.softAPConfig(AP_IP, AP_IP, AP_MASK);
  WiFi.setSleep(false);                // lowest latency

  delay(300);                          // let the Wi-Fi load settle, then
  updateBattery(true);                 // first reading (default ADC range covers ~0-3.1 V)

  Serial.print("AP \""); Serial.print(AP_SSID); Serial.print("\" at http://");
  Serial.println(WiFi.softAPIP());

  server.on("/", handleRoot);
  server.on("/cmd", handleCmd);
  server.onNotFound(handleNotFound);
  server.begin();

  lastCmdMs = millis();
}

// ---------------------------------- Loop ----------------------------
void loop() {
  server.handleClient();
  uint32_t now = millis();

  // Failsafe
  if (now - lastCmdMs > FAILSAFE_MS) {
    targetL = 0;
    targetR = 0;
  }

  // Ramp
  if (now - lastRampMs >= RAMP_TICK_MS) {
    lastRampMs = now;
    currentL = rampToward(currentL, targetL);
    currentR = rampToward(currentR, targetR);
    applyMotors();
    if (currentL != 0 || currentR != 0) lastMotionMs = now;
  }

  // Battery + client count
  if (now - lastBattMs >= BATT_INTERVAL_MS) {
    lastBattMs = now;
    updateBattery(false);
    static uint32_t lastLogMs = 0;
    if (BATTERY_MONITOR && VBAT_LOG && now - lastLogMs >= 5000) {
      lastLogMs = now;
      Serial.printf("Battery %.3f V (now %.3f V) -> %d %%\n", vbat, sampleBattery(), battPct);
    }
    clientConnected = WiFi.softAPgetStationNum() > 0;
  }

  // Blue LED: steady = phone connected, blinking = waiting for a phone
  if (clientConnected) {
    digitalWrite(PIN_LED, HIGH);
  } else if (now - lastBlinkMs >= LED_BLINK_MS) {
    lastBlinkMs = now;
    ledState = !ledState;
    digitalWrite(PIN_LED, ledState ? HIGH : LOW);
  }
}
