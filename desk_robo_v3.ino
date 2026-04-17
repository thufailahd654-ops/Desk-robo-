/*
 * ================================================
 *  DESK ROBO v3 — ESP32 WiFi + OLED Expressions
 *  Motors: 2x 5V Stepper + ULN2003 driver
 *  Display: 0.96" SSD1306 128x64 OLED (I2C)
 *  By: Rawbotics
 * ================================================
 *
 *  MOTOR WIRING:
 *  Left Motor  (ULN2003 #1): IN1=19, IN2=18, IN3=5,  IN4=17(TX2)
 *  Right Motor (ULN2003 #2): IN1=16(RX2), IN2=4, IN3=2, IN4=15
 *
 *  OLED WIRING (I2C):
 *  OLED VCC  → ESP32 3.3V
 *  OLED GND  → ESP32 GND
 *  OLED SDA  → ESP32 GPIO 21
 *  OLED SCL  → ESP32 GPIO 22
 *
 *  LIBRARIES TO INSTALL (Arduino Library Manager):
 *  1. Adafruit SSD1306
 *  2. Adafruit GFX Library
 */

#include <Adafruit_GFX.h>
#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_SSD1306.h>
#include <WebServer.h>

// ── OLED Setup ────────────────────────────────
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ── WiFi Credentials ──────────────────────────
const char* ssid     = "Airtel_Themmayath";
const char* password = "9895077988";

// ── Motor Pins ────────────────────────────────
#define L_IN1 19
#define L_IN2 18
#define L_IN3 5
#define L_IN4 17
#define R_IN1 16
#define R_IN2 4
#define R_IN3 2
#define R_IN4 15

// ── Stepper sequence ──────────────────────────
const int stepSeq[8][4] = {
  {1,0,0,0},{1,1,0,0},{0,1,0,0},{0,1,1,0},
  {0,0,1,0},{0,0,1,1},{0,0,0,1},{1,0,0,1}
};

// ── State ─────────────────────────────────────
String direction  = "stop";
bool   robotOn    = true;
bool   autoMode   = false;
int    speedLevel = 5;
int    leftStep   = 0;
int    rightStep  = 0;
int    currentFace = 0; // 0=normal,1=sleepy,2=angry,3=sad,4=excited,5=dead

unsigned long lastStepTime   = 0;
unsigned long stepInterval   = 3000;
unsigned long lastAutoChange = 0;
unsigned long lastBlinkTime  = 0;
unsigned long lastFaceUpdate = 0;
bool blinkState = false;
int  autoStepCount  = 0;
int  autoStepTarget = 0;
String autoDir = "stop";

WebServer server(80);

// ─────────────────────────────────────────────
//  OLED FACE DRAWING
// ─────────────────────────────────────────────

// Draw one rounded square eye
// cx,cy = center, w,h = size, pupilOffX = pupil shift
void drawEye(int cx, int cy, int w, int h, int pupilOffX, int pupilOffY) {
  int r = 5; // corner radius
  display.fillRoundRect(cx - w/2, cy - h/2, w, h, r, WHITE);
  // pupil (dark circle inside)
  display.fillCircle(cx + pupilOffX, cy + pupilOffY, 5, BLACK);
}

// Draw one sleepy eye (half closed — filled bottom half black)
void drawSleepyEye(int cx, int cy, int w, int h) {
  int r = 5;
  display.fillRoundRect(cx - w/2, cy - h/2, w, h, r, WHITE);
  // cover top half to make droopy
  display.fillRect(cx - w/2, cy - h/2, w, h/2, BLACK);
  // redraw top border
  display.drawRoundRect(cx - w/2, cy - h/2, w, h, r, WHITE);
}

// Draw angry eye (eyebrow slash on top inner corner)
void drawAngryEye(int cx, int cy, int w, int h, bool isLeft) {
  int r = 5;
  display.fillRoundRect(cx - w/2, cy - h/2, w, h, r, WHITE);
  display.fillCircle(cx, cy, 5, BLACK);
  // angry eyebrow
  if (isLeft) {
    display.drawLine(cx - w/2, cy - h/2 - 5, cx + w/2, cy - h/2 - 2, WHITE);
  } else {
    display.drawLine(cx - w/2, cy - h/2 - 2, cx + w/2, cy - h/2 - 5, WHITE);
  }
}

// Draw sad eye (drooped outer corner)
void drawSadEye(int cx, int cy, int w, int h, bool isLeft) {
  int r = 5;
  display.fillRoundRect(cx - w/2, cy - h/2, w, h, r, WHITE);
  display.fillCircle(cx, cy + 3, 5, BLACK);
  // sad line above outer corner
  if (isLeft) {
    display.drawLine(cx - w/2, cy - h/2 - 2, cx + w/2, cy - h/2 - 6, WHITE);
  } else {
    display.drawLine(cx - w/2, cy - h/2 - 6, cx + w/2, cy - h/2 - 2, WHITE);
  }
}

// Draw excited eye (wide open, small pupil)
void drawExcitedEye(int cx, int cy, int w, int h) {
  int r = 5;
  display.fillRoundRect(cx - w/2, cy - h/2, w, h, r, WHITE);
  display.fillCircle(cx, cy, 4, BLACK);
  display.fillCircle(cx + 2, cy - 2, 2, WHITE); // shine dot
}

// Draw X eye (dead)
void drawDeadEye(int cx, int cy, int s) {
  int h = s / 2;
  display.drawLine(cx - h, cy - h, cx + h, cy + h, WHITE);
  display.drawLine(cx + h, cy - h, cx - h, cy + h, WHITE);
  // thicker X
  display.drawLine(cx - h + 1, cy - h, cx + h + 1, cy + h, WHITE);
  display.drawLine(cx + h + 1, cy - h, cx - h + 1, cy + h, WHITE);
}

// Eye positions (left eye center, right eye center)
#define LEX 38
#define REX 90
#define EYE_Y 32
#define EYE_W 28
#define EYE_H 22

void drawFace(int face, bool blink) {
  display.clearDisplay();

  if (face == 5) {
    // DEAD — X eyes
    drawDeadEye(LEX, EYE_Y, 20);
    drawDeadEye(REX, EYE_Y, 20);
    display.display();
    return;
  }

  if (blink) {
    // blink = thin line
    display.fillRoundRect(LEX - EYE_W/2, EYE_Y - 2, EYE_W, 4, 2, WHITE);
    display.fillRoundRect(REX - EYE_W/2, EYE_Y - 2, EYE_W, 4, 2, WHITE);
    display.display();
    return;
  }

  if (face == 0) {
    // NORMAL — symmetric, pupils centered
    drawEye(LEX, EYE_Y, EYE_W, EYE_H, 0, 0);
    drawEye(REX, EYE_Y, EYE_W, EYE_H, 0, 0);
  }
  else if (face == 1) {
    // SLEEPY
    drawSleepyEye(LEX, EYE_Y, EYE_W, EYE_H);
    drawSleepyEye(REX, EYE_Y, EYE_W, EYE_H);
  }
  else if (face == 2) {
    // ANGRY
    drawAngryEye(LEX, EYE_Y, EYE_W, EYE_H, true);
    drawAngryEye(REX, EYE_Y, EYE_W, EYE_H, false);
  }
  else if (face == 3) {
    // SAD — pupils look down
    drawSadEye(LEX, EYE_Y, EYE_W, EYE_H, true);
    drawSadEye(REX, EYE_Y, EYE_W, EYE_H, false);
  }
  else if (face == 4) {
    // EXCITED — wide eyes
    drawExcitedEye(LEX, EYE_Y, EYE_W + 4, EYE_H + 4);
    drawExcitedEye(REX, EYE_Y, EYE_W + 4, EYE_H + 4);
  }

  display.display();
}

// ─────────────────────────────────────────────
//  HTML PAGE
// ─────────────────────────────────────────────
String buildPage() {
  String h = "";
  h += "<!DOCTYPE html><html lang='en'><head>";
  h += "<meta charset='UTF-8'>";
  h += "<meta name='viewport' content='width=device-width,initial-scale=1,user-scalable=no'>";
  h += "<title>DESK ROBO</title>";
  h += "<link href='https://fonts.googleapis.com/css2?family=Orbitron:wght@400;700;900&family=Share+Tech+Mono&display=swap' rel='stylesheet'>";
  h += "<style>";
  h += ":root{--bg:#060a10;--panel:#0d1520;--border:#1a2d45;--accent:#00e5ff;--accent2:#ff6b00;--green:#00ff88;--red:#ff2d55;--yellow:#ffe600;--text:#c8dff0;--dim:#3a5570;}";
  h += "*{margin:0;padding:0;box-sizing:border-box;-webkit-tap-highlight-color:transparent;}";
  h += "body{background:var(--bg);font-family:'Share Tech Mono',monospace;color:var(--text);min-height:100vh;display:flex;flex-direction:column;align-items:center;overflow-x:hidden;background-image:radial-gradient(ellipse 80% 40% at 50% 0%,rgba(0,229,255,0.06) 0%,transparent 70%),repeating-linear-gradient(0deg,transparent,transparent 39px,rgba(0,229,255,0.04) 40px),repeating-linear-gradient(90deg,transparent,transparent 39px,rgba(0,229,255,0.04) 40px);}";
  h += "header{width:100%;padding:18px 24px 10px;display:flex;align-items:center;justify-content:space-between;border-bottom:1px solid var(--border);background:rgba(13,21,32,0.95);backdrop-filter:blur(10px);position:sticky;top:0;z-index:10;}";
  h += ".logo{font-family:'Orbitron',monospace;font-weight:900;font-size:1.3rem;letter-spacing:3px;color:var(--accent);text-shadow:0 0 20px rgba(0,229,255,0.5);}";
  h += ".logo span{color:var(--accent2);}";
  h += ".badge{font-size:0.6rem;letter-spacing:2px;color:var(--dim);margin-top:2px;}";
  h += ".dot{width:10px;height:10px;border-radius:50%;background:var(--green);box-shadow:0 0 10px var(--green);animation:pulse 2s infinite;}";
  h += ".dot.off{background:var(--red);box-shadow:0 0 10px var(--red);animation:none;}";
  h += "@keyframes pulse{0%,100%{opacity:1}50%{opacity:0.3}}";
  h += "main{width:100%;max-width:440px;padding:18px 14px 40px;display:flex;flex-direction:column;gap:16px;}";
  h += ".panel{background:var(--panel);border:1px solid var(--border);border-radius:12px;padding:16px;position:relative;overflow:hidden;}";
  h += ".panel::before{content:'';position:absolute;top:0;left:0;right:0;height:1px;background:linear-gradient(90deg,transparent,var(--accent),transparent);opacity:0.4;}";
  h += ".plabel{font-size:0.58rem;letter-spacing:3px;color:var(--dim);margin-bottom:14px;}";
  h += ".stats{display:grid;grid-template-columns:1fr 1fr 1fr;gap:10px;}";
  h += ".sbox{background:rgba(0,0,0,0.3);border:1px solid var(--border);border-radius:8px;padding:10px 6px;text-align:center;}";
  h += ".sval{font-family:'Orbitron',monospace;font-size:0.9rem;font-weight:700;color:var(--accent);}";
  h += ".slbl{font-size:0.52rem;letter-spacing:2px;color:var(--dim);margin-top:4px;}";
  h += ".dpad{display:grid;grid-template-columns:1fr 1fr 1fr;grid-template-rows:1fr 1fr 1fr;gap:10px;aspect-ratio:1;max-width:260px;margin:0 auto;}";
  h += ".btn{background:rgba(0,229,255,0.05);border:1px solid var(--border);border-radius:10px;display:flex;align-items:center;justify-content:center;cursor:pointer;transition:all 0.12s;user-select:none;-webkit-user-select:none;min-height:70px;}";
  h += ".btn svg{width:28px;height:28px;color:var(--accent);transition:all 0.12s;}";
  h += ".btn:active{background:rgba(0,229,255,0.15);border-color:var(--accent);box-shadow:0 0 20px rgba(0,229,255,0.2);}";
  h += ".btn:active svg{transform:scale(1.2);filter:drop-shadow(0 0 6px var(--accent));}";
  h += ".empty{pointer-events:none;background:transparent;border-color:transparent;}";
  h += ".btnstop{background:rgba(255,107,0,0.08);border-color:rgba(255,107,0,0.3);}";
  h += ".btnstop svg{color:var(--accent2);}";
  h += ".btnstop:active{background:rgba(255,107,0,0.2);border-color:var(--accent2);}";
  h += ".mviz{display:flex;justify-content:space-around;align-items:center;margin-top:16px;}";
  h += ".mind{display:flex;flex-direction:column;align-items:center;gap:6px;}";
  h += ".mring{width:54px;height:54px;border-radius:50%;border:2px solid var(--border);display:flex;align-items:center;justify-content:center;transition:all 0.2s;}";
  h += ".mring.fwd{border-color:var(--accent);box-shadow:0 0 15px rgba(0,229,255,0.3);}";
  h += ".mring.bwd{border-color:var(--accent2);box-shadow:0 0 15px rgba(255,107,0,0.3);}";
  h += ".minner{width:30px;height:30px;border-radius:50%;background:var(--border);}";
  h += ".mring.fwd .minner{background:rgba(0,229,255,0.2);animation:rcw 0.5s linear infinite;}";
  h += ".mring.bwd .minner{background:rgba(255,107,0,0.2);animation:rccw 0.5s linear infinite;}";
  h += "@keyframes rcw{to{transform:rotate(360deg)}}";
  h += "@keyframes rccw{to{transform:rotate(-360deg)}}";
  h += ".mlbl{font-size:0.58rem;letter-spacing:2px;color:var(--dim);}";
  h += ".mdir{font-size:0.6rem;color:var(--accent);height:14px;}";
  h += ".sprow{display:flex;align-items:center;gap:12px;}";
  h += ".spbtn{width:44px;height:44px;border-radius:8px;background:rgba(0,229,255,0.06);border:1px solid var(--border);cursor:pointer;display:flex;align-items:center;justify-content:center;font-size:1.5rem;color:var(--accent);flex-shrink:0;user-select:none;-webkit-user-select:none;}";
  h += ".spbtn:active{background:rgba(0,229,255,0.15);border-color:var(--accent);}";
  h += ".trk{flex:1;height:6px;background:var(--border);border-radius:3px;}";
  h += ".fill{height:100%;border-radius:3px;background:linear-gradient(90deg,var(--accent),#0090b0);transition:width 0.3s;box-shadow:0 0 10px rgba(0,229,255,0.3);}";
  h += ".spval{font-family:'Orbitron',monospace;font-size:0.85rem;font-weight:700;color:var(--accent);min-width:24px;text-align:right;}";
  // Face buttons grid
  h += ".facegrid{display:grid;grid-template-columns:repeat(3,1fr);gap:10px;}";
  h += ".fbtn{background:rgba(0,229,255,0.05);border:1px solid var(--border);border-radius:10px;padding:12px 6px;display:flex;flex-direction:column;align-items:center;gap:6px;cursor:pointer;transition:all 0.15s;user-select:none;-webkit-user-select:none;}";
  h += ".fbtn:active,.fbtn.active{background:rgba(0,229,255,0.15);border-color:var(--accent);box-shadow:0 0 15px rgba(0,229,255,0.2);}";
  h += ".fbtn.active{border-color:var(--accent);}";
  h += ".ficon{font-size:1.5rem;}";
  h += ".flbl{font-size:0.52rem;letter-spacing:2px;color:var(--dim);}";
  // Auto button
  h += ".autobtn{width:100%;padding:14px;border-radius:10px;background:rgba(255,230,0,0.06);border:1px solid rgba(255,230,0,0.3);color:var(--yellow);font-family:'Orbitron',monospace;font-size:0.8rem;font-weight:700;letter-spacing:3px;cursor:pointer;transition:all 0.2s;user-select:none;-webkit-user-select:none;text-align:center;}";
  h += ".autobtn:active,.autobtn.active{background:rgba(255,230,0,0.18);border-color:var(--yellow);box-shadow:0 0 20px rgba(255,230,0,0.2);}";
  // Power
  h += ".pwrap{display:flex;flex-direction:column;align-items:center;gap:12px;}";
  h += ".pbtn{width:80px;height:80px;border-radius:50%;border:2px solid var(--green);background:radial-gradient(circle,rgba(0,255,136,0.1),transparent 70%);cursor:pointer;display:flex;align-items:center;justify-content:center;transition:all 0.2s;position:relative;box-shadow:0 0 20px rgba(0,255,136,0.15);}";
  h += ".pbtn::before{content:'';position:absolute;inset:-6px;border-radius:50%;border:1px solid rgba(0,255,136,0.2);animation:spin 4s linear infinite;}";
  h += "@keyframes spin{to{transform:rotate(360deg)}}";
  h += ".pbtn svg{color:var(--green);width:36px;height:36px;}";
  h += ".pbtn.off{border-color:var(--red);background:radial-gradient(circle,rgba(255,45,85,0.1),transparent 70%);}";
  h += ".pbtn.off::before{border-color:rgba(255,45,85,0.2);animation:none;}";
  h += ".pbtn.off svg{color:var(--red);}";
  h += ".pbtn:active{transform:scale(0.92);}";
  h += ".pstat{font-size:0.68rem;letter-spacing:3px;color:var(--green);}";
  h += ".pstat.off{color:var(--red);}";
  h += "footer{font-size:0.52rem;letter-spacing:2px;color:var(--dim);text-align:center;padding:0 0 24px;}";
  h += "</style></head><body>";

  // Header
  h += "<header><div><div class='logo'>DESK<span>ROBO</span></div><div class='badge'>RAWBOTICS.IO // ESP32 v3</div></div><div class='dot' id='dot'></div></header>";
  h += "<main>";

  // Stats
  h += "<div class='panel'><div class='stats'>";
  h += "<div class='sbox'><div class='sval' id='sdir'>STOP</div><div class='slbl'>DIRECTION</div></div>";
  h += "<div class='sbox'><div class='sval' id='sspd'>5</div><div class='slbl'>SPEED LVL</div></div>";
  h += "<div class='sbox'><div class='sval' id='sconn'>OK</div><div class='slbl'>SIGNAL</div></div>";
  h += "</div></div>";

  // D-Pad
  h += "<div class='panel'><div class='plabel'>&#9658; MOVEMENT</div>";
  h += "<div class='dpad'>";
  h += "<div class='btn empty'></div>";
  h += "<div class='btn' ontouchstart='sc(\"forward\")' ontouchend='sc(\"stop\")' onmousedown='sc(\"forward\")' onmouseup='sc(\"stop\")' onmouseleave='sc(\"stop\")'><svg viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2.5' stroke-linecap='round' stroke-linejoin='round'><polyline points='18 15 12 9 6 15'/></svg></div>";
  h += "<div class='btn empty'></div>";
  h += "<div class='btn' ontouchstart='sc(\"left\")' ontouchend='sc(\"stop\")' onmousedown='sc(\"left\")' onmouseup='sc(\"stop\")' onmouseleave='sc(\"stop\")'><svg viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2.5' stroke-linecap='round' stroke-linejoin='round'><polyline points='15 18 9 12 15 6'/></svg></div>";
  h += "<div class='btn btnstop' ontouchstart='sc(\"stop\")' onmousedown='sc(\"stop\")'><svg viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2.5' stroke-linecap='round' stroke-linejoin='round'><rect x='6' y='6' width='12' height='12' rx='2'/></svg></div>";
  h += "<div class='btn' ontouchstart='sc(\"right\")' ontouchend='sc(\"stop\")' onmousedown='sc(\"right\")' onmouseup='sc(\"stop\")' onmouseleave='sc(\"stop\")'><svg viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2.5' stroke-linecap='round' stroke-linejoin='round'><polyline points='9 18 15 12 9 6'/></svg></div>";
  h += "<div class='btn empty'></div>";
  h += "<div class='btn' ontouchstart='sc(\"backward\")' ontouchend='sc(\"stop\")' onmousedown='sc(\"backward\")' onmouseup='sc(\"stop\")' onmouseleave='sc(\"stop\")'><svg viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2.5' stroke-linecap='round' stroke-linejoin='round'><polyline points='6 9 12 15 18 9'/></svg></div>";
  h += "<div class='btn empty'></div>";
  h += "</div>";
  // Motor viz
  h += "<div class='mviz'>";
  h += "<div class='mind'><div class='mring' id='mL'><div class='minner'></div></div><div class='mlbl'>LEFT</div><div class='mdir' id='dL'></div></div>";
  h += "<div style='color:var(--dim);font-size:0.55rem;letter-spacing:2px;text-align:center'>MOTOR<br>STATUS</div>";
  h += "<div class='mind'><div class='mring' id='mR'><div class='minner'></div></div><div class='mlbl'>RIGHT</div><div class='mdir' id='dR'></div></div>";
  h += "</div></div>";

  // Auto mode button
  h += "<div class='panel'><div class='plabel'>&#9658; AUTO MODE</div>";
  h += "<div class='autobtn' id='autobtn' onclick='toggleAuto()'>&#9654; AUTO EXPLORE</div>";
  h += "</div>";

  // Speed
  h += "<div class='panel'><div class='plabel'>&#9658; SPEED CONTROL</div>";
  h += "<div class='sprow'>";
  h += "<div class='spbtn' ontouchstart='cs(-1)' onmousedown='cs(-1)'>&#8722;</div>";
  h += "<div class='trk'><div class='fill' id='spf' style='width:50%'></div></div>";
  h += "<div class='spval' id='spv'>5</div>";
  h += "<div class='spbtn' ontouchstart='cs(1)' onmousedown='cs(1)'>&#43;</div>";
  h += "</div></div>";

  // Face selector
  h += "<div class='panel'><div class='plabel'>&#9658; OLED EXPRESSION</div>";
  h += "<div class='facegrid'>";
  h += "<div class='fbtn active' id='f0' onclick='setFace(0)'><div class='ficon'>&#128069;</div><div class='flbl'>NORMAL</div></div>";
  h += "<div class='fbtn' id='f1' onclick='setFace(1)'><div class='ficon'>&#128564;</div><div class='flbl'>SLEEPY</div></div>";
  h += "<div class='fbtn' id='f2' onclick='setFace(2)'><div class='ficon'>&#128545;</div><div class='flbl'>ANGRY</div></div>";
  h += "<div class='fbtn' id='f3' onclick='setFace(3)'><div class='ficon'>&#128546;</div><div class='flbl'>SAD</div></div>";
  h += "<div class='fbtn' id='f4' onclick='setFace(4)'><div class='ficon'>&#129321;</div><div class='flbl'>EXCITED</div></div>";
  h += "<div class='fbtn' id='f5' onclick='setFace(5)'><div class='ficon'>&#128128;</div><div class='flbl'>DEAD</div></div>";
  h += "</div></div>";

  // Power
  h += "<div class='panel'><div class='plabel'>&#9658; POWER</div>";
  h += "<div class='pwrap'>";
  h += "<div class='pbtn' id='pb' onclick='tp()'><svg viewBox='0 0 24 24' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round'><path d='M18.36 6.64a9 9 0 1 1-12.73 0'/><line x1='12' y1='2' x2='12' y2='12'/></svg></div>";
  h += "<div class='pstat' id='ps'>ONLINE</div>";
  h += "</div></div>";

  h += "</main>";
  h += "<footer>RAWBOTICS.IO &nbsp;&middot;&nbsp; DESK ROBO v3</footer>";

  // JS
  h += "<script>";
  h += "var spd=5,on=true,autoOn=false,curFace=0;";

  h += "function send(d){";
  h += "fetch('/cmd?dir='+d+'&s='+spd)";
  h += ".then(function(){document.getElementById('sconn').textContent='OK';})";
  h += ".catch(function(){document.getElementById('sconn').textContent='ERR';});";
  h += "ui(d);}";

  h += "function sc(d){if(!on)return;if(autoOn&&d!='stop')return;send(d);}";

  h += "function ui(d){";
  h += "var lbl={forward:'FWD',backward:'BWD',left:'LEFT',right:'RIGHT',stop:'STOP'};";
  h += "document.getElementById('sdir').textContent=lbl[d]||'STOP';";
  h += "var mL=document.getElementById('mL'),mR=document.getElementById('mR');";
  h += "var dL=document.getElementById('dL'),dR=document.getElementById('dR');";
  h += "mL.className='mring';mR.className='mring';dL.textContent='';dR.textContent='';";
  h += "if(d=='forward'){mL.classList.add('fwd');mR.classList.add('fwd');dL.textContent='FWD';dR.textContent='FWD';}";
  h += "if(d=='backward'){mL.classList.add('bwd');mR.classList.add('bwd');dL.textContent='BWD';dR.textContent='BWD';}";
  h += "if(d=='left'){mL.classList.add('bwd');mR.classList.add('fwd');dL.textContent='BWD';dR.textContent='FWD';}";
  h += "if(d=='right'){mL.classList.add('fwd');mR.classList.add('bwd');dL.textContent='FWD';dR.textContent='BWD';}";
  h += "}";

  h += "function cs(v){spd=spd+v;if(spd<1)spd=1;if(spd>10)spd=10;";
  h += "document.getElementById('spv').textContent=spd;";
  h += "document.getElementById('sspd').textContent=spd;";
  h += "document.getElementById('spf').style.width=(spd*10)+'%';}";

  h += "function toggleAuto(){";
  h += "autoOn=!autoOn;";
  h += "var btn=document.getElementById('autobtn');";
  h += "if(autoOn){btn.className='autobtn active';btn.innerHTML='&#9646;&#9646; AUTO ON';}";
  h += "else{btn.className='autobtn';btn.innerHTML='&#9654; AUTO EXPLORE';send('stop');}";
  h += "fetch('/auto?state='+(autoOn?'1':'0'));}";

  h += "function setFace(f){";
  h += "for(var i=0;i<6;i++){document.getElementById('f'+i).classList.remove('active');}";
  h += "document.getElementById('f'+f).classList.add('active');";
  h += "curFace=f;";
  h += "fetch('/face?f='+f);}";

  h += "function tp(){on=!on;";
  h += "var b=document.getElementById('pb'),s=document.getElementById('ps'),dot=document.getElementById('dot');";
  h += "if(on){b.className='pbtn';s.className='pstat';s.textContent='ONLINE';dot.className='dot';}";
  h += "else{b.className='pbtn off';s.className='pstat off';s.textContent='OFFLINE';dot.className='dot off';send('stop');autoOn=false;document.getElementById('autobtn').className='autobtn';document.getElementById('autobtn').innerHTML='&#9654; AUTO EXPLORE';}";
  h += "fetch('/power?state='+(on?'1':'0'));}";

  h += "document.addEventListener('keydown',function(e){";
  h += "if(e.key=='ArrowUp'){e.preventDefault();sc('forward');}";
  h += "else if(e.key=='ArrowDown'){e.preventDefault();sc('backward');}";
  h += "else if(e.key=='ArrowLeft'){e.preventDefault();sc('left');}";
  h += "else if(e.key=='ArrowRight'){e.preventDefault();sc('right');}";
  h += "else if(e.key==' '){e.preventDefault();sc('stop');}});";
  h += "document.addEventListener('keyup',function(e){";
  h += "if(e.key=='ArrowUp'||e.key=='ArrowDown'||e.key=='ArrowLeft'||e.key=='ArrowRight'){sc('stop');}});";
  h += "</script></body></html>";
  return h;
}

// ─────────────────────────────────────────────
//  MOTOR HELPERS
// ─────────────────────────────────────────────
void stepMotor(int stp, int p1, int p2, int p3, int p4) {
  digitalWrite(p1, stepSeq[stp][0]);
  digitalWrite(p2, stepSeq[stp][1]);
  digitalWrite(p3, stepSeq[stp][2]);
  digitalWrite(p4, stepSeq[stp][3]);
}

void releaseMotors() {
  digitalWrite(L_IN1,LOW);digitalWrite(L_IN2,LOW);
  digitalWrite(L_IN3,LOW);digitalWrite(L_IN4,LOW);
  digitalWrite(R_IN1,LOW);digitalWrite(R_IN2,LOW);
  digitalWrite(R_IN3,LOW);digitalWrite(R_IN4,LOW);
}

// ─────────────────────────────────────────────
//  WEB HANDLERS
// ─────────────────────────────────────────────
void handleRoot()  { server.send(200,"text/html",buildPage()); }

void handleCmd() {
  if (server.hasArg("dir")) direction = server.arg("dir");
  if (server.hasArg("s")) {
    speedLevel   = server.arg("s").toInt();
    stepInterval = map(speedLevel, 1, 10, 8000, 800);
  }
  server.send(200,"text/plain","OK");
}

void handlePower() {
  if (server.hasArg("state")) {
    robotOn = (server.arg("state") == "1");
    if (!robotOn) { direction="stop"; autoMode=false; releaseMotors(); }
  }
  server.send(200,"text/plain","OK");
}

void handleAuto() {
  if (server.hasArg("state")) {
    autoMode = (server.arg("state") == "1");
    if (!autoMode) { direction="stop"; }
  }
  server.send(200,"text/plain","OK");
}

void handleFace() {
  if (server.hasArg("f")) {
    currentFace = server.arg("f").toInt();
    drawFace(currentFace, false);
  }
  server.send(200,"text/plain","OK");
}

// ─────────────────────────────────────────────
//  AUTO MODE — random motion
// ─────────────────────────────────────────────
String randomDir() {
  int r = random(0, 4);
  if (r == 0) return "forward";
  if (r == 1) return "backward";
  if (r == 2) return "left";
  return "right";
}

void handleAutoMode() {
  unsigned long now = millis();
  if (now - lastAutoChange > (unsigned long)(random(600, 2000))) {
    lastAutoChange = now;
    autoDir = randomDir();
    direction = autoDir;
  }
}

// ─────────────────────────────────────────────
//  SETUP
// ─────────────────────────────────────────────
void setup() {
  Serial.begin(115200);

  // OLED init
  Wire.begin(21, 22);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED not found!");
  } else {
    display.clearDisplay();
    display.setTextColor(WHITE);
    display.setTextSize(1);
    display.setCursor(20, 20);
    display.println("DESK ROBO v3");
    display.setCursor(20, 35);
    display.println("rawbotics.io");
    display.display();
    delay(1500);
  }

  // Motor pins
  pinMode(L_IN1,OUTPUT);pinMode(L_IN2,OUTPUT);
  pinMode(L_IN3,OUTPUT);pinMode(L_IN4,OUTPUT);
  pinMode(R_IN1,OUTPUT);pinMode(R_IN2,OUTPUT);
  pinMode(R_IN3,OUTPUT);pinMode(R_IN4,OUTPUT);
  releaseMotors();

  // WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  display.clearDisplay();
  display.setCursor(10,28);
  display.println("Connecting WiFi...");
  display.display();

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.print("IP: http://");
  Serial.println(WiFi.localIP());

  // Show IP on OLED
  display.clearDisplay();
  display.setCursor(10, 20);
  display.println("Connected!");
  display.setCursor(10, 35);
  display.println(WiFi.localIP());
  display.display();
  delay(2000);

  // Draw default face
  drawFace(0, false);

  server.on("/",      handleRoot);
  server.on("/cmd",   handleCmd);
  server.on("/power", handlePower);
  server.on("/auto",  handleAuto);
  server.on("/face",  handleFace);
  server.begin();
  Serial.println("Server ready.");
}

// ─────────────────────────────────────────────
//  LOOP
// ─────────────────────────────────────────────
void loop() {
  server.handleClient();

  // Auto mode logic
  if (robotOn && autoMode) {
    handleAutoMode();
  }

  // Power off
  if (!robotOn) {
    releaseMotors();
    // Show dead face when off
    if (currentFace != 5) {
      currentFace = 5;
      drawFace(5, false);
    }
    return;
  }

  // Blink every ~3 seconds
  unsigned long nowMs = millis();
  if (nowMs - lastBlinkTime > 3000) {
    lastBlinkTime = nowMs;
    blinkState = true;
    lastFaceUpdate = nowMs;
  }
  if (blinkState && nowMs - lastFaceUpdate > 120) {
    blinkState = false;
    drawFace(currentFace, false);
  }
  if (blinkState) {
    drawFace(currentFace, true);
  }

  // Stop motors
  if (direction == "stop") {
    releaseMotors();
    return;
  }

  // Step timing
  unsigned long nowUs = micros();
  if (nowUs - lastStepTime < stepInterval) return;
  lastStepTime = nowUs;

  if (direction == "forward") {
    leftStep  = (leftStep  + 1) % 8;
    rightStep = (rightStep + 1) % 8;
    stepMotor(leftStep,  L_IN1,L_IN2,L_IN3,L_IN4);
    stepMotor(rightStep, R_IN1,R_IN2,R_IN3,R_IN4);
  } else if (direction == "backward") {
    leftStep  = (leftStep  + 7) % 8;
    rightStep = (rightStep + 7) % 8;
    stepMotor(leftStep,  L_IN1,L_IN2,L_IN3,L_IN4);
    stepMotor(rightStep, R_IN1,R_IN2,R_IN3,R_IN4);
  } else if (direction == "left") {
    leftStep  = (leftStep  + 7) % 8;
    rightStep = (rightStep + 1) % 8;
    stepMotor(leftStep,  L_IN1,L_IN2,L_IN3,L_IN4);
    stepMotor(rightStep, R_IN1,R_IN2,R_IN3,R_IN4);
  } else if (direction == "right") {
    leftStep  = (leftStep  + 1) % 8;
    rightStep = (rightStep + 7) % 8;
    stepMotor(leftStep,  L_IN1,L_IN2,L_IN3,L_IN4);
    stepMotor(rightStep, R_IN1,R_IN2,R_IN3,R_IN4);
  }
}
