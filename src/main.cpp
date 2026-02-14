#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// Include standard fonts with more sizes and minimal options
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeMono9pt7b.h>
#include <Fonts/FreeSerif9pt7b.h>
#include <Fonts/TomThumb.h>
#include <Fonts/Org_01.h>
#include <Fonts/Picopixel.h>

#include "config.h"
#include <ESP8266WiFiMulti.h>
#include <DNSServer.h>
#include <U8g2_for_Adafruit_GFX.h>

ESP8266WiFiMulti wifiMulti;
const byte DNS_PORT = 53;
DNSServer dnsServer;
U8G2_FOR_ADAFRUIT_GFX u8g2font;

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_SDA 14
#define OLED_SCL 12

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
ESP8266WebServer server(80);

String currentMsg = "HELLO WORLD I'M ESP8266!";
int currentAnim = 1; 
int currentFont = 8; // Start with Korean Unifont
int currentMultiplier = 1; 
unsigned long lastUpdate = 0;
int xPos = SCREEN_WIDTH;
bool blinkState = true;
int charIndex = 0;
float scale = 1.0;
bool scaleUp = true;
int sysInfoYOffset = 0;

const GFXfont* fonts[] = {
  NULL,               // 0: Default
  &FreeSans9pt7b,     // 1
  &FreeSans12pt7b,    // 2
  &FreeMono9pt7b,     // 3
  &FreeSerif9pt7b,    // 4
  &Org_01,            // 5
  &TomThumb,          // 6
  &Picopixel          // 7
};

bool connectedFromWeb = false;
bool showSystemInfo = false;

const char* HTML_CONTENT = R"rawliteral(
<!DOCTYPE html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1.0'><title>ESP8266 FONT-VIEWER</title>
<style>
body{background:#0a0b1e;color:#00d4ff;font-family:sans-serif;text-align:center;padding:15px;margin:0}
.box{background:rgba(255,255,255,0.05);padding:20px;border-radius:20px;margin:10px auto;max-width:500px;box-shadow:0 10px 30px rgba(0,0,0,0.5);border:1px solid rgba(0,212,255,0.2);backdrop-filter:blur(10px)}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:10px}
input,select,button{width:100%;padding:12px;margin:8px 0;border-radius:10px;border:1px solid #00d4ff;background:#16213e;color:#fff;font-size:16px;box-sizing:border-box;outline:none}
button{background:#00d4ff;color:#000;font-weight:bold;cursor:pointer;border:none;grid-column:span 2;margin-top:15px;text-transform:uppercase;letter-spacing:1px;transition:0.3s}
button:active{transform:scale(0.95)}
h1{letter-spacing:4px;margin-bottom:15px;font-size:22px;text-shadow:0 0 10px #00d4ff}
label{display:block;text-align:left;margin-top:8px;font-size:11px;color:#888;text-transform:uppercase;letter-spacing:1px}
.toggle-box{display:flex;align-items:center;justify-content:center;gap:10px;background:rgba(255,255,255,0.05);padding:10px;border-radius:10px;margin:10px 0;cursor:pointer;border:1px solid rgba(0,212,255,0.3)}
</style></head>
<body><div class='box'><h1>ESP8266 FONT-VIEWER</h1>
<label>MESSAGE (한글 가능)</label>
<input type='text' id='m' placeholder='Enter Message' maxlength='32' value="HELLO WORLD I'M ESP8266!">
<div class='toggle-box' onclick="const c=document.getElementById('sys');c.checked=!c.checked;update()">
  <input type='checkbox' id='sys' style='width:20px;height:20px' onclick='event.stopPropagation()'>
  <span style='font-size:14px;font-weight:bold'>[ SHOW SYSTEM INFO MODE ]</span>
</div>
<div class='grid'>
  <div><label>ANIMATION</label><select id='a'><option value='0'>STATIC</option><option value='1' selected>SCROLL</option><option value='2'>BLINK</option><option value='3'>TYPEWRITER</option><option value='4'>PULSE</option></select></div>
  <div><label>ZOOM LEVEL</label><select id='s'><option value='1' selected>1x (Original)</option><option value='2'>2x (Bold)</option><option value='3'>3x (Huge)</option></select></div>
</div>
<label>FONT SELECTION</label>
<select id='f'>
  <optgroup label="MULTILINGUAL">
    <option value='8' selected>KOREAN (Unifont)</option>
  </optgroup>
  <optgroup label="MINIMAL (Recommended for Zoom)">
    <option value='6'>TOM THUMB (Smallest)</option>
    <option value='5'>ORG 01 (Pixel Art)</option>
    <option value='7'>PICOPIXEL</option>
  </optgroup>
  <optgroup label="SMOOTH">
    <option value='1'>SANS - 9pt</option>
    <option value='2'>SANS - 12pt</option>
    <option value='0'>SYSTEM FIXED</option>
  </optgroup>
</select>
<button onclick='update()'>APPLY TO DEVICE</button>
</div><script>
function update(){
  const m=document.getElementById('m').value;
  const a=document.getElementById('a').value;
  const f=document.getElementById('f').value;
  const s=document.getElementById('s').value;
  const sys=document.getElementById('sys').checked?'1':'0';
  fetch(`/u?m=${encodeURIComponent(m)}&a=${a}&f=${f}&s=${s}&sys=${sys}`);
}
</script></body></html>
)rawliteral";

void handleRoot() {
  server.send(200, "text/html", HTML_CONTENT);
}

void handleUpdate() {
  if(server.hasArg("m")) currentMsg = server.arg("m");
  if(server.hasArg("a")) currentAnim = server.arg("a").toInt();
  if(server.hasArg("f")) currentFont = server.arg("f").toInt();
  if(server.hasArg("s")) currentMultiplier = server.arg("s").toInt();
  if(server.hasArg("sys")) showSystemInfo = (server.arg("sys") == "1");
  
  if(currentFont < 0 || currentFont > 9) currentFont = 6;
  if(currentMultiplier < 1 || currentMultiplier > 4) currentMultiplier = 1;
  
  connectedFromWeb = true;
  xPos = SCREEN_WIDTH; charIndex = 0; scale = 1.0;
  server.send(200, "text/plain", "OK");
}

String getUptimeString() {
  unsigned long sec = millis() / 1000;
  unsigned long m = sec / 60;
  unsigned long h = m / 60;
  sec %= 60; m %= 60;
  char buf[16];
  sprintf(buf, "%luh %lum %lus", h, m, sec);
  return String(buf);
}

const int SYS_TEXT_COUNT = 16;  // 텍스트 줄 수
const int SMILEY_LINES = 5;    // 스마일 아이콘용 여백 (빈줄 + 아이콘3줄분 + 빈줄)
const int SYS_LINE_COUNT = SYS_TEXT_COUNT + SMILEY_LINES;

String getSysInfoLine(int i) {
  switch(i) {
    case 0:  return "=== SYSTEM INFO ===";
    case 1:  return "";
    case 2:  return "Chip: ESP8266EX";
    case 3:  return "ID: " + String(ESP.getChipId(), HEX);
    case 4:  return "CPU: " + String(ESP.getCpuFreqMHz()) + "MHz";
    case 5:  return "Crystal: 26MHz";
    case 6:  return "";
    case 7:  return "Heap: " + String(ESP.getFreeHeap()/1024.0,1) + "KB free";
    case 8:  return "Flash: " + String(ESP.getFlashChipRealSize()/1024.0/1024.0,1) + "MB";
    case 9:  return "Sketch: " + String(ESP.getSketchSize()/1024.0,1) + "KB / " + String(ESP.getFreeSketchSpace()/1024.0,1) + "KB";
    case 10: return "SDK: " + String(ESP.getSdkVersion());
    case 11: return "";
    case 12: return "WiFi: " + WiFi.SSID();
    case 13: return "IP: " + WiFi.localIP().toString();
    case 14: return "RSSI: " + String(WiFi.RSSI()) + "dBm";
    case 15: return "Up: " + getUptimeString();
    default: return "";  // 16~19는 스마일 영역 (텍스트 없음)
  }
}

void drawSmiley(int cx, int cy) {
  // 얼굴 윤곽 (반지름 12)
  display.drawCircle(cx, cy, 12, SSD1306_WHITE);
  // 눈
  display.fillCircle(cx - 4, cy - 4, 1, SSD1306_WHITE);
  display.fillCircle(cx + 4, cy - 4, 1, SSD1306_WHITE);
  // 입 (아크)
  for(int a = 30; a <= 150; a += 5) {
    float rad = a * 3.14159 / 180.0;
    int sx = cx + (int)(7 * cos(rad));
    int sy = cy + (int)(7 * sin(rad));
    display.drawPixel(sx, sy, SSD1306_WHITE);
  }
}

void drawSystemInfoScroll() {
  display.setFont(NULL);
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  int lineH = 10; // 줄 높이 (8px 폰트 + 2px 간격)
  int totalH = SYS_LINE_COUNT * lineH;

  if(millis() - lastUpdate > 50) {
    sysInfoYOffset--;
    if(sysInfoYOffset < -totalH) sysInfoYOffset = SCREEN_HEIGHT;
    lastUpdate = millis();
  }

  for(int i = 0; i < SYS_LINE_COUNT; i++) {
    int y = sysInfoYOffset + i * lineH;
    // 화면 밖이면 아래에서 다시 나타남
    if(y < -lineH) y += totalH + SCREEN_HEIGHT;
    if(y >= 0 && y < SCREEN_HEIGHT) {
      if(i < SYS_TEXT_COUNT) {
        // 텍스트 줄
        String line = getSysInfoLine(i);
        int16_t x1, y1; uint16_t w, h;
        display.getTextBounds(line, 0, 0, &x1, &y1, &w, &h);
        int x = (i == 0) ? (128 - w) / 2 : 2;
        display.setCursor(x, y);
        display.print(line);
      } else if(i == SYS_TEXT_COUNT + 2) {
        // 스마일 아이콘 (중앙)
        drawSmiley(64, y + 5);
      }
    }
  }
}

// Unified cursor positioning helper
void setCenteredCursor(String msg, int baseY) {
  if (currentFont == 8 || currentFont == 9) {
    // u8g2 한글 폰트: 글자당 약 12px 기준으로 중앙 정렬
    int textWidth = msg.length() * 12;
    int x = (128 - textWidth) / 2;
    display.setCursor(x, baseY);
    u8g2font.setCursor(x, baseY);
  } else {
    int16_t x1, y1; uint16_t w, h;
    display.getTextBounds(msg, 0, 0, &x1, &y1, &w, &h);
    int x = (128 - w) / 2 - x1;
    int y = baseY - h/2 - y1;
    display.setCursor(x, y);
  }
}

void setFontConfig() {
  if (currentFont == 8 || currentFont == 9) {
    u8g2font.setFont(u8g2_font_unifont_t_korean1);
    u8g2font.setFontMode(1);
    u8g2font.setForegroundColor(SSD1306_WHITE);
  } else {
    display.setFont(fonts[currentFont]);
    display.setTextSize(currentMultiplier);
  }
}

void smartPrint(String msg) {
  if (currentFont == 8 || currentFont == 9) u8g2font.print(msg);
  else display.print(msg);
}

void drawStatic(String msg) {
  setFontConfig();
  int targetY = connectedFromWeb ? 32 : 24;
  setCenteredCursor(msg, targetY);
  smartPrint(msg);
}

void drawScroll(String msg) {
  setFontConfig();
  display.setTextWrap(false);
  int targetY = (currentFont == 8 || currentFont == 9) ? 38 : 32;
  display.setCursor(xPos, targetY);
  if (currentFont == 8 || currentFont == 9) u8g2font.setCursor(xPos, targetY);
  smartPrint(msg);
  if(millis() - lastUpdate > 30) {
    xPos -= 2;
    int textWidth = msg.length() * ((currentFont == 8 || currentFont == 9) ? 12 : 6 * currentMultiplier);
    if(xPos < -(textWidth + 30)) xPos = SCREEN_WIDTH;
    lastUpdate = millis();
  }
}

void drawBlink(String msg) {
  if(millis() - lastUpdate > 500) { blinkState = !blinkState; lastUpdate = millis(); }
  if(blinkState) {
    setFontConfig();
    int targetY = connectedFromWeb ? 32 : 24;
    setCenteredCursor(msg, targetY);
    smartPrint(msg);
  }
}

void drawTypewriter(String msg) {
  if(millis() - lastUpdate > 150) { charIndex++; lastUpdate = millis(); }
  if(charIndex > (int)msg.length()) { if(millis() - lastUpdate > 2000) charIndex = 0; }
  setFontConfig();
  String sub = msg.substring(0, charIndex);
  int targetY = connectedFromWeb ? 32 : 24;
  setCenteredCursor(msg, targetY);
  smartPrint(sub);
  if(millis() % 1000 < 500) display.print("_");
}

void drawPulse(String msg) { 
  if(millis() - lastUpdate > 40) { if(scaleUp) scale += 0.05; else scale -= 0.05; if(scale > 1.3) scaleUp = false; if(scale < 0.7) scaleUp = true; lastUpdate = millis(); } 
  setFontConfig();
  if (currentFont != 8 && currentFont != 9) display.setTextSize((scale > 1.1) ? currentMultiplier + 1 : currentMultiplier);
  int targetY = connectedFromWeb ? 32 : 24;
  setCenteredCursor(msg, targetY);
  smartPrint(msg);
}


void setup() {
  Serial.begin(74880);
  Wire.begin(OLED_SDA, OLED_SCL);
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    for(;;);
  }

  u8g2font.begin(display); // 한글 엔진 시작

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0,0);
  display.println("WIFI ADAPTING...");
  display.display();

  WiFi.persistent(false); // 기존 설정 지우기
  WiFi.mode(WIFI_STA);
  
  // --- 전략 1: 집 (Home) ---
  display.println("> Trying Home WiFi");
  display.display();
  WiFi.begin(WIFI_SSID_HOME, WIFI_PW_HOME);
  int retry = 0;
  while (WiFi.status() != WL_CONNECTED && retry < 20) {
    delay(500); display.print("."); display.display();
    retry++;
  }

  // --- 전략 2: 아이폰 핫스팟 (Mobile) ---
  if (WiFi.status() != WL_CONNECTED) {
    display.println("\n> Waiting for iPhone");
    display.println("  (Check Max Compatibility)");
    display.display();
    
    // 강제 설정 해제 (DHCP 사용)
    WiFi.disconnect();
    delay(1000);
    WiFi.begin(WIFI_SSID_MOBILE, WIFI_PW_MOBILE);
    
    retry = 0;
    // 아이폰을 위해 30초(60회) 동안 인내심 있게 대기
    while (WiFi.status() != WL_CONNECTED && retry < 60) {
      delay(500); 
      if (retry % 10 == 0) display.print(">"); 
      display.display();
      retry++;
    }
  }

  bool isAP = false;
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\nAll WiFi Failed. Starting RESCUE AP...");
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASSWORD);
    dnsServer.start(DNS_PORT, "*", WiFi.softAPIP()); // 모든 도메인을 기기 IP로 연결
    isAP = true;
  }

  MDNS.begin("espfont");
  server.on("/", handleRoot);
  server.on("/u", handleUpdate);
  // Captive Portal용 404 핸들러 (어떤 주소를 쳐도 제어판으로)
  server.onNotFound([]() {
    server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString(), true);
    server.send(302, "text/plain", "");
  });
  server.begin();

  display.clearDisplay();
  display.setCursor(0,0);
  if (isAP) {
    display.println("!! RESCUE MODE !!");
    display.println("Connect to WiFi:");
    display.println("VIBE_BILLBOARD_AP");
    display.println("Browser will pop up");
  } else {
    String currentSSID = WiFi.SSID();
    if (currentSSID == WIFI_SSID_HOME) {
      display.println("WELCOME HOME!");
      display.println("--------------------");
      display.println("MIHO Network Active");
    } else {
      display.println("VIBE ON THE ROAD!");
      display.println("--------------------");
      display.println("iPhone Hotspot Link");
    }
    display.println("");
    display.print("IP: ");
    display.println(WiFi.localIP().toString());
  }
  display.display();
  delay(4000);
}

void loop() {
  static unsigned long lastWiFiCheck = 0;
  
  // 비상 모드(AP)가 아닐 때만 주기적으로 연결 상태 확인 및 자동 복구
  if (!(WiFi.getMode() & WIFI_AP)) {
    if (millis() - lastWiFiCheck > 5000) {
      if (WiFi.status() != WL_CONNECTED) {
        wifiMulti.run();
        Serial.println("WiFi Link Lost. Reconnecting...");
      }
      lastWiFiCheck = millis();
    }
  }

  dnsServer.processNextRequest(); 
  server.handleClient();
  MDNS.update();
  
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  
  String currentIP = WiFi.localIP().toString();

  if (showSystemInfo) {
    drawSystemInfoScroll();
  } else {
    String msgToDisplay = currentMsg;

    // 연결이 끊겼을 때의 메시지 처리
    if (WiFi.status() != WL_CONNECTED && !(WiFi.getMode() & WIFI_AP)) {
      msgToDisplay = "WIFI DISCONNECTED";
    }

    switch (currentAnim) {
      case 0: drawStatic(msgToDisplay); break;
      case 1: drawScroll(msgToDisplay); break;
      case 2: drawBlink(msgToDisplay); break;
      case 3: drawTypewriter(msgToDisplay); break;
      case 4: drawPulse(msgToDisplay); break;
    }
  }
  
  // 하단 상태바 logic
  if (!connectedFromWeb) {
    display.setFont(NULL);
    display.setTextSize(1);
    display.drawFastHLine(0, 54, 128, SSD1306_WHITE);
    display.setCursor(0, 56);
    
    if (WiFi.getMode() & WIFI_AP) {
      display.print("RESCUE: 192.168.4.1");
    } else {
      if (WiFi.status() == WL_CONNECTED) {
        display.print("IP: "); display.print(currentIP);
      } else {
        display.print("WiFi Connecting...");
      }
    }
  }
  
  display.display();
  yield();
}
