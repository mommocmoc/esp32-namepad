# CLAUDE.md

> **Notice for AI Agents & Engineers**:
> Please refer to **[AGENT.md](./AGENT.md)** for full project architecture, hardware pinouts, build/flash workflows, and deterministic jitter rules.

---

## Quick Reference Commands

```bash
# 1. Pack webapp after editing data/index.html
bash tools/pack.sh

# 2. Build firmware
python3 -m platformio run

# 3. Flash firmware to ESP32-S3
python3 -m platformio run -t upload

# 4. Flash LittleFS filesystem (Web App)
python3 -m platformio run -t uploadfs

# 5. Run deterministic algorithm tests
python3 -m platformio test -e native
```

For detailed setup, environment instructions, and operational boundaries, see **`AGENT.md`**.


---

## 하드웨어

| 항목 | 값 |
|---|---|
| 보드 | Waveshare ESP32-S3-Touch-LCD-2 |
| MCU | ESP32-S3, 8MB PSRAM, 16MB Flash |
| LCD | 2.0" IPS, **240×320**, ST7789T3, SPI |
| 터치 | CST816D (I2C) — 이 프로젝트에선 선택적 |
| 저장소 | TF(microSD) 슬롯 |
| 방향 | **세로(portrait), rotation 0.** 240 = width, 320 = height |

> **핀 정의는 추측하지 말 것.** 같은 보드를 이미 구동 중인
> `esp32-nanobanana-cam` 저장소에서 LCD·SD 핀 설정과 LovyanGFX 초기화 코드를
> 그대로 복사해 온다. Waveshare 문서 페이지에는 GPIO 번호가 텍스트로 없다.

---

## 현재 상태

- ✅ **웹앱 완성** — `data/index.html` (단일 파일, gzip 8.3KB). 아이패드에서 검증됨.
- ⬜ **펌웨어 미착수** — 이번 작업 범위.

---

## 저장소 구조 (목표)

```
platformio.ini
data/
  index.html            # 웹앱 원본 (수정 금지 대상 아님, 하지만 변경 시 gzip 재생성)
  index.html.gz         # LittleFS에 올라가는 실제 파일
src/
  main.cpp
  wiggle.h / wiggle.cpp # 지터 해시 + 렌더러  ← 스펙이 가장 엄격한 부분
  drawing.h / drawing.cpp # JSON 파싱 → Drawing 구조체
  net.cpp               # WiFi + 웹서버 라우팅
  storage.cpp           # LittleFS, SD 갤러리
test/
  test_wiggle.cpp       # 골든 벡터 검증 (아래 표)
secrets.h               # .gitignore 대상. WIFI_SSID / WIFI_PASS
tools/
  pack.sh               # index.html → index.html.gz
```

---

## 데이터 계약 — `POST /draw`

그림은 **비트맵이 아니라 벡터 스트로크**로 전송된다. 이게 이 프로젝트의 핵심 설계 결정이다.
비트맵이면 보드가 꿈틀거리게 만들 수 없고, 페이로드도 수십 배 커진다.

`Content-Type: application/json`

```json
{
  "v": 1,
  "w": 240,
  "h": 320,
  "bg": "#FFFFFF",
  "wig": 1,
  "amp": 1.1,
  "fps": 8,
  "frames": 3,
  "s": [
    { "c": "#FF7EB6", "t": 6, "p": [70, 120, 60, 104, 70, 92] }
  ]
}
```

| 필드 | 의미 |
|---|---|
| `v` | 포맷 버전. `1`이 아니면 **400**으로 거절 |
| `w`, `h` | 항상 240, 320. 다르면 거절 (스케일링 로직을 만들지 말 것) |
| `bg` | 종이 색 `#RRGGBB`. 흰색/크림/하늘 3종 중 하나 |
| `wig` | 1이면 꿈틀 재생, 0이면 정지 화면 |
| `amp` | 지터 진폭(px). 기본 1.1 |
| `fps` | 꿈틀 프레임 레이트. 기본 8 |
| `frames` | 지터 프레임 수. 기본 3 |
| `s[].c` | 선 색 `#RRGGBB` |
| `s[].t` | 선 굵기(px). **3 / 6 / 11 중 하나.** 3 미만은 2인치 화면에서 안 보여서 웹앱이 막아둠 |
| `s[].p` | `[x0,y0,x1,y1,…]` 평탄 배열. 0.5 단위 float. 점이 1개면 점(dot) |

**제약**
- 스트로크 최대 400개, 총 점 9000개 (웹앱이 강제)
- 최악 페이로드 약 82KB. **바디 상한 128KB**로 잡고, 초과 시 413
- 좌표는 웹앱이 0~240 / 0~320으로 클램프하지만 **펌웨어에서도 다시 클램프**한다

**응답**: 성공 `200 {"ok":true}`, 파싱 실패 `400`, 크기 초과 `413`.
웹앱은 상태 문구만 보여주므로 바디 내용에 의존하지 않는다.

### 그 외 라우트

| 라우트 | 용도 |
|---|---|
| `GET /` | `index.html.gz`를 `Content-Encoding: gzip`으로 서빙 |
| `GET /health` | `{"ok":true,"v":1}` — 웹앱 대기열 재시도용 (미구현) |

---

## 꿈틀 알고리즘 — 비트 단위로 웹앱과 일치해야 함

미리보기와 실제 화면이 **같은 그림**이어야 한다는 게 이 프로젝트의 약속이다.
그래서 지터는 난수가 아니라 `(스트로크 인덱스, 점 인덱스, 프레임)`의 결정론적 해시다.

JS의 `Math.imul`은 uint32 랩어라운드 곱셈이므로 C에서 그대로 대응된다.

```c
static inline uint32_t wp_hash(uint32_t a, uint32_t b, uint32_t c) {
  uint32_t x = (a * 0x9E3779B1u) ^ (b * 0x85EBCA77u) ^ (c * 0xC2B2AE3Du);
  x ^= x >> 15;
  x *= 0x2545F491u;
  x ^= x >> 13;
  return x;
}

// s = 스트로크 인덱스, i = 점 인덱스, f = 프레임 (0..frames-1)
static inline void wp_jitter(uint32_t s, uint32_t i, uint32_t f,
                             float amp, float *ox, float *oy) {
  uint32_t h = wp_hash(s * 131u + 7u, i, f + 1u);
  *ox = ((float)(h & 1023u)        / 1023.0f - 0.5f) * 2.0f * amp;
  *oy = ((float)((h >> 10) & 1023u) / 1023.0f - 0.5f) * 2.0f * amp;
}
```

### 골든 벡터 (amp = 1.1) — `test/test_wiggle.cpp`에 반드시 넣을 것

| s | i | f | hash | ox | oy |
|---:|---:|---:|---|---:|---:|
| 0 | 0 | 0 | 0x441767DD | 1.026882 | -0.082796 |
| 0 | 0 | 1 | 0xA2FDDB19 | 0.605376 | 0.805376 |
| 0 | 1 | 0 | 0x557CEBE5 | 1.044086 | 0.676344 |
| 1 | 0 | 0 | 0xD53BCDA6 | -0.192473 | 0.523656 |
| 3 | 17 | 2 | 0xC5A2749E | -0.760215 | -0.762366 |
| 39 | 199 | 1 | 0xF9326013 | -1.059140 | -0.773118 |

오차 허용 1e-4. **이 표가 깨지면 미리보기와 화면이 달라진다 — 다른 걸 고치기 전에 이것부터 맞춘다.**

---

## 렌더링 규칙

웹앱의 캔버스 렌더러와 같은 기하를 그려야 한다. 웹앱도 곡선 보간 없이
**직선 세그먼트 + 둥근 끝/이음**으로만 그린다 (보드가 못 하는 걸 미리보기가 하면 거짓말이 되므로).

1. PSRAM에 `LGFX_Sprite` 240×320 16bpp 프레임버퍼(153.6KB)를 잡는다
2. 매 프레임: `bg`로 채움 → 스트로크 순서대로 → `pushSprite(0,0)`
3. 각 스트로크: 점마다 `wig`가 1일 때만 지터를 더하고, 인접 점을 두께 `t`의
   선으로 잇는다. 끝과 이음은 둥글게 (반지름 `t/2`의 원을 각 점에 찍고
   그 사이를 두꺼운 선으로 채우는 방식이면 충분)
4. 점이 1개인 스트로크는 반지름 `t/2` 원
5. 프레임 인덱스 `f = (millis() / (1000/fps)) % frames`
6. `wig == 0`이면 `f = 0` 고정, 그리고 **다시 그리지 않는다** (정지 화면)

**색 변환** — `#RRGGBB` → RGB565:
```c
uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
```
웹앱 팔레트는 RGB565에서 뭉개지지 않는 색으로 골라둔 것이라 그대로 변환하면 된다.

**깜빡임 금지.** 스프라이트에 다 그린 뒤 한 번에 push. 화면에 직접 그리면 안 된다.

---

## 보안 경계 — 협상 대상 아님

이 장치는 **아이의 그림**을 다룬다. 로컬 전용이라서 안전한 구조이고, 그 전제를 깨는 변경은 하지 않는다.

- ❌ 클라우드 업로드, 외부 API 호출, 텔레메트리, 분석 — 전부 금지
- ❌ SoftAP 모드로 공개 AP를 띄우는 것 — 홈 와이파이 STA 모드만 사용
- ❌ UPnP/NAT-PMP로 포트를 여는 코드 — 절대 넣지 말 것.
      (사용자에게도 공유기 포트포워딩을 열지 말라고 이미 안내돼 있다)
- ❌ WiFi 자격증명을 소스에 하드코딩하거나 커밋 — `secrets.h`는 `.gitignore`
- ✅ mDNS로 `nanobanana.local` 광고 — IP를 외울 필요가 없어진다
- ✅ 바디 크기 상한과 JSON 깊이 제한을 반드시 건다 (파싱 전에 길이부터 확인)

---

## 작업 순서

1. `platformio.ini` — `esp32-s3-devkitc-1`, `board_build.psram_type`, LittleFS 파티션
   (16MB 플래시 기준으로 앱 4MB + SPIFFS 여유), 라이브러리:
   `lovyan03/LovyanGFX`, `bblanchon/ArduinoJson@^7`, `esp32async/ESPAsyncWebServer`
2. LCD 초기화 — nanobanana-cam에서 핀·LGFX 설정 이식, 컬러바 테스트로 확인
3. `wiggle.cpp` + `test_wiggle.cpp` — 골든 벡터 통과부터. **렌더러보다 먼저.**
4. 하드코딩한 예제 `Drawing`으로 렌더러 검증 (꿈틀이 눈에 보이는지)
5. WiFi STA + mDNS + LittleFS에서 `/` 서빙
6. `POST /draw` — ArduinoJson으로 스트리밍 파싱. 바디가 크므로
   `AsyncWebServer`의 body 콜백으로 청크를 모은 뒤 파싱한다
7. 수신 성공 시 SD `/gallery/NNNN.json`에 원본 JSON 저장 (아이 그림을 지우지 않는 게 요구사항)
8. 부팅 시 `/gallery`의 마지막 그림을 복원해서 표시

---

## 다음 단계 후보 (지금은 범위 밖)

- 웹앱 측 **전송 대기열**: 보드가 꺼져 있으면 `localStorage`에 저장했다가
  `/health`가 살아나면 재전송. 지금은 "보드가 자는 중이에요"만 뜬다
- 갤러리 모드: 버튼/터치로 지난 그림 넘겨보기
- 스티커 스프라이트: 사용자가 이번 범위에서 뺐지만, 렌더러가 좌표 기반이라
  `s[]`에 `{"k":"sticker","id":…,"x":…,"y":…}` 항목을 추가하는 식으로 확장 가능

---

## 명령

```bash
pio run                      # 빌드
pio run -t upload            # 펌웨어 플래시
pio run -t uploadfs          # data/ → LittleFS
pio test -e native           # 골든 벡터 테스트 (호스트에서)
pio device monitor -b 115200

bash tools/pack.sh           # index.html → index.html.gz 재생성
```

---

## 하지 말 것

- **비트맵/PNG/JPEG 전송으로 바꾸지 말 것.** 벡터인 이유가 꿈틀거림이다
- **지터 상수·해시를 "개선"하지 말 것.** 웹앱과 어긋나는 순간 미리보기가 거짓말이 된다.
  꼭 바꿔야 하면 `data/index.html`의 `hash()`/`jitter()`와 골든 벡터 표를 **같은 커밋에서** 함께 고친다
- **최소 선 굵기 3px 규칙을 완화하지 말 것.** 2인치 화면에서 안 보여서 생긴 제약이다
- 좌표계를 240×320 밖으로 일반화하지 말 것. 이 장치는 한 종류의 화면만 본다
- `index.html`을 여러 파일로 쪼개지 말 것. LittleFS 요청 수와 gzip 효율 때문에 단일 파일이다
