# ESP8266 FONT-VIEWER

ESP8266 + SSD1306 OLED(128x64) 기반 한글 지원 미니 전광판.
웹 브라우저에서 메시지, 애니메이션, 폰트를 실시간 제어.

![Web UI](screenshot.png)

## Project Structure

```
.
├── src/main.cpp              # 메인 펌웨어 (웹서버 + OLED 렌더링 + WiFi)
├── include/
│   ├── config.h              # WiFi 크리덴셜 (gitignore 대상)
│   └── config.h.example      # config 템플릿
├── platformio.ini            # PlatformIO 빌드 설정
├── index.html                # OLED Canvas 시뮬레이터 (독립 프리뷰용)
├── check_ip.py               # 시리얼에서 IP 자동 탐지 유틸리티
└── screenshot.png
```

## Hardware

| Part | Spec |
|------|------|
| MCU | ESP8266 NodeMCU v2 (80MHz, 80KB RAM, 4MB Flash) |
| Display | SSD1306 OLED 128x64 I2C |
| SDA | GPIO 14 (D5) |
| SCL | GPIO 12 (D6) |
| I2C Addr | 0x3C |

## Build & Upload

```bash
# PlatformIO CLI
pio run --target upload

# 시리얼 모니터 (baud: 74880)
pio device monitor

# IP 자동 탐지
python check_ip.py
```

## Configuration

`include/config.h` 생성 (gitignore 대상):

```c
#ifndef CONFIG_H
#define CONFIG_H

#define WIFI_SSID_HOME    "YOUR_HOME_SSID"
#define WIFI_PW_HOME      "YOUR_HOME_PW"
#define WIFI_SSID_MOBILE  "YOUR_IPHONE_HOTSPOT"
#define WIFI_PW_MOBILE    "YOUR_HOTSPOT_PW"

#endif
```

## Architecture

### WiFi 연결 전략 (3-stage fallback)

```
1. Home WiFi (10초 타임아웃)
       │ 실패
       ▼
2. Mobile Hotspot (30초 타임아웃, iPhone 호환)
       │ 실패
       ▼
3. Rescue AP 모드
   SSID: VIBE_BILLBOARD_AP / PW: 12345678
   Captive Portal → 192.168.4.1
```

- mDNS 지원: `http://billboard.local`
- WiFi 끊김 시 5초 간격 자동 재연결 시도

### Web API

| Endpoint | Method | Description |
|----------|--------|-------------|
| `/` | GET | 제어판 HTML 반환 |
| `/u` | GET | 디스플레이 업데이트 |

`/u` 파라미터:

| Param | Type | Range | Description |
|-------|------|-------|-------------|
| `m` | string | max 32자 | 표시할 메시지 |
| `a` | int | 0-4 | 애니메이션 (0:Static, 1:Scroll, 2:Blink, 3:Typewriter, 4:Pulse) |
| `f` | int | 0-8 | 폰트 인덱스 |
| `s` | int | 1-3 | 줌 배율 |
| `sys` | 0/1 | | 시스템 정보 모드 ON/OFF |

### Font Map

| Index | Font | Type | Note |
|-------|------|------|------|
| 0 | System Fixed | Adafruit GFX | 6x8 기본 |
| 1 | FreeSans 9pt | Adafruit GFX | |
| 2 | FreeSans 12pt | Adafruit GFX | |
| 3 | FreeMono 9pt | Adafruit GFX | |
| 4 | FreeSerif 9pt | Adafruit GFX | |
| 5 | Org_01 | Adafruit GFX | Pixel Art |
| 6 | TomThumb | Adafruit GFX | 최소 크기, 줌 확대 추천 |
| 7 | Picopixel | Adafruit GFX | |
| 8 | Unifont Korean | U8g2 | 한글 지원 (KS X 1001, ~2350자) |

### Rendering Pipeline

```
loop()
  ├── WiFi 상태 체크 (5초 주기)
  ├── DNS / WebServer / mDNS 처리
  ├── display.clearDisplay()
  ├── 애니메이션 함수 호출 (drawStatic/drawScroll/drawBlink/drawTypewriter/drawPulse)
  │     ├── setFontConfig()     → Adafruit GFX 또는 U8g2 폰트 설정
  │     ├── setCenteredCursor() → 중앙 정렬 (U8g2는 글자당 12px 기준)
  │     └── smartPrint()        → 폰트 타입에 따라 display.print / u8g2font.print 분기
  ├── 하단 상태바 (웹 연결 전에만 표시)
  └── display.display()
```

## Dependencies (platformio.ini)

| Library | Version | Purpose |
|---------|---------|---------|
| Adafruit SSD1306 | ^2.5.10 | OLED 드라이버 |
| Adafruit GFX Library | ^1.11.9 | 그래픽 엔진 |
| U8g2_for_Adafruit_GFX | ^1.8.0 | 한글 폰트 렌더링 |
| Adafruit BusIO | ^1.14.1 | I2C 통신 |

## Memory Usage

```
RAM:   58.6%  (48KB / 80KB)
Flash: 36.0%  (376KB / 1MB)
```

## Known Issues & Constraints

### ESP8266 메모리 한계
- `u8g2_font_unifont_t_korean1` (14KB) 사용 가능 → KS X 1001 기본 한글 2,350자
- `u8g2_font_unifont_t_korean2` (70KB) 사용 불가 → `.rodata` 섹션 RAM 초과
- 일부 희귀 한글 음절 표시 불가 (하드웨어 한계)

### 브라우저 호환성
- **Safari**: 정상 동작 (권장)
- **Chrome (macOS)**: 로컬 네트워크 HTTP 접속 차단 이슈
  - `시스템 설정 > 개인정보 보호 및 보안 > 로컬 네트워크` → Chrome 허용
  - `chrome://settings/security` → 보안 DNS 사용 OFF
  - `chrome://net-internals/#hsts` → IP 도메인 보안 정책 삭제
  - Chrome 145+ 에서 `block-insecure-private-network-requests` 플래그 제거됨 (설정 불가)
- **Chromium 기반 (Zen Browser 등)**: 정상 동작 확인

### 스크롤 애니메이션
- `display.setTextWrap(false)` 필수 — 미설정 시 2번째 줄부터 점프 현상 발생

---
*Last Updated: 2026-02-14*
