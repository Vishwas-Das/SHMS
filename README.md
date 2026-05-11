<div align="center">

# ⚡ CommandCenter

### *A Smart Weather + Room Control System built on the ESP32*

An IoT hub that fuses **environmental sensing**, a **physical 4×4 keypad**, **dual on-device displays**, an **addressable NeoPixel**, and a **modern web dashboard** — all kept in sync through **Blynk Cloud** with **ThingSpeak** handling long-term analytics.

<br />

[![Platform](https://img.shields.io/badge/Platform-ESP32-E7352C?style=for-the-badge&logo=espressif&logoColor=white)](https://www.espressif.com/)
[![Framework](https://img.shields.io/badge/Framework-Arduino-00979D?style=for-the-badge&logo=arduino&logoColor=white)](https://www.arduino.cc/)
[![Blynk](https://img.shields.io/badge/Cloud-Blynk-2DB94D?style=for-the-badge&logo=blynk&logoColor=white)](https://blynk.io/)
[![ThingSpeak](https://img.shields.io/badge/Analytics-ThingSpeak-D62020?style=for-the-badge)](https://thingspeak.com/)
[![Tailwind](https://img.shields.io/badge/UI-TailwindCSS-06B6D4?style=for-the-badge&logo=tailwindcss&logoColor=white)](https://tailwindcss.com/)
[![License](https://img.shields.io/badge/License-MIT-blue.svg?style=for-the-badge)](#-license)

</div>

---

## 📑 Table of Contents

- [🎯 What it does](#-what-it-does)
- [✨ Feature highlights](#-feature-highlights)
- [🧭 System architecture](#-system-architecture)
- [🧰 Hardware bill of materials](#-hardware-bill-of-materials)
- [🗺️ ESP32 pinout](#️-esp32-pinout)
- [🎹 Keypad map](#-keypad-map)
- [🎨 Scene modes](#-scene-modes)
- [🛰️ Virtual pin reference](#️-virtual-pin-reference)
- [🌐 Web dashboard](#-web-dashboard)
- [🚀 Getting started](#-getting-started)
- [🧠 Engineering notes](#-engineering-notes)
- [📂 Project structure](#-project-structure)
- [🛠️ Troubleshooting](#️-troubleshooting)
- [📜 License](#-license)

---

## 🎯 What it does

CommandCenter turns a single ESP32 into a **room automation hub**:

- Continuously samples **temperature, humidity, ambient light, and a user-tunable knob** and publishes them in real time.
- Responds to a wall-mounted **4×4 I²C keypad** for fast, no-phone-needed control of 8 appliances and 7 ambience scenes.
- Drives a **320×240 TFT** for rich telemetry and a **128×64 OLED** as an always-on clock.
- Uses an **addressable NeoPixel** as a scene light — colour, brightness and animation change with the active mode.
- Mirrors every state change to the **Blynk mobile app** *and* a **custom web dashboard** running in any browser.
- Streams historical readings to **ThingSpeak** every 20 seconds so you can chart the last N days without writing a logger.

The keypad, the Blynk app, and the web dashboard are **three peers** — whatever you touch on one surfaces instantly on the other two.

---

## ✨ Feature highlights

| | |
|---|---|
| 🌡️ **Multi-sensor fusion** | DHT11 (temp+humidity), LM35 (analog temp), LDR (light), 10 kΩ potentiometer, DS1307 RTC |
| 🎹 **Hardware keypad** | 4×4 I²C matrix — 16 shortcuts covering rooms, appliances, scenes, and panic |
| 🖥️ **Dual displays** | Full-colour TFT for live telemetry + OLED that survives Wi-Fi outages |
| 💡 **7 ambience scenes** | Relax · Focus · Party (rainbow HSV) · Sleep · Read · Default · Emergency |
| 📱 **Two-way Blynk bridge** | 30+ virtual pins keep firmware, mobile app, and web UI in lockstep |
| 📈 **Historical analytics** | ThingSpeak write every 20 s — temperature, humidity, LDR, pot |
| 🚨 **Safety rails** | Adjustable temp-alert threshold, panic button, emergency blink, push event |
| 🌙 **Auto-dim** | NeoPixel eases down when the LDR says the room is dark |
| ⏱️ **Heartbeat + uptime** | Onboard LED pulse + `HH:MM:SS` uptime stream |
| 🌐 **Zero-install dashboard** | Single `dashboard.html` — double-click, no build step, no server |

---

## 🧭 System architecture

```mermaid
flowchart LR
    subgraph PHY["🛋️  Physical Room"]
        KP["4×4 I²C Keypad"]
        DHT["DHT11"]
        LM["LM35"]
        LDR["LDR"]
        POT["Potentiometer"]
        RTC["DS1307 RTC"]
        TFT["320×240 TFT"]
        OLED["128×64 OLED"]
        NEO["NeoPixel"]
        LED["Onboard LED"]
    end

    subgraph MCU["⚡ ESP32 · smart_room.ino"]
        FW["Firmware<br/>State machine · Timers · Handlers"]
    end

    subgraph CLOUD["☁️ Cloud"]
        BL["Blynk<br/>virtual pins V0–V37"]
        TS["ThingSpeak<br/>channel fields 1-4"]
    end

    subgraph UI["📱 Clients"]
        APP["Blynk Mobile App"]
        WEB["dashboard.html<br/>(browser)"]
    end

    KP  --> FW
    DHT --> FW
    LM  --> FW
    LDR --> FW
    POT --> FW
    RTC --> FW
    FW  --> TFT
    FW  --> OLED
    FW  --> NEO
    FW  --> LED
    FW  <-->|WebSocket| BL
    FW  -->|HTTP every 20 s| TS
    BL  <-->|REST| APP
    BL  <-->|Polling REST| WEB
```

### Event loop cadences

| Task | Interval | Source |
|------|----------|--------|
| Keypad scan | 50 ms | `timer.setInterval(50L, scanKeypad)` |
| Party animation | 80 ms | `partyTick` — hue + 800 per tick |
| Emergency blink | 500 ms | `emergencyTick` |
| Heartbeat LED | 1 s | `heartbeatTick` |
| Blynk push (sensors) | 2 s | `publishToBlynk` |
| TFT + OLED refresh | 2 s | `refreshDisplays` |
| Uptime push | 5 s | `publishUptime` |
| ThingSpeak write | 20 s | `publishToThingSpeak` (min 15 s) |

---

## 🧰 Hardware bill of materials

| Component | Role | Notes |
|-----------|------|-------|
| **ESP32 Dev Module** | MCU + Wi-Fi | Any 30-pin ESP32 dev kit |
| **DHT11** | Temperature + humidity | 1 s minimum sample interval |
| **LM35** | Analog temperature | Secondary / redundancy sensor |
| **LDR + 10 kΩ** | Ambient light | Voltage divider on an ADC pin |
| **10 kΩ Potentiometer** | User input | Currently reported, open slot for a control |
| **DS1307 RTC** | Real-time clock | I²C; retains time across power cycles |
| **TFT 320×240** | Main display | Driven via **TFT_eSPI** (User_Setup.h) |
| **SSD1306 OLED 128×64** | Always-on clock | I²C via `ACROBOTIC_SSD1306` |
| **I²C 4×4 Keypad** | Physical control | Address **`0x3D`** |
| **WS2812 NeoPixel** | Scene light | 1 pixel, expandable |
| **Onboard LED (GPIO 2)** | Door-lock indicator + heartbeat | — |

---

## 🗺️ ESP32 pinout

| Peripheral | Interface | Pin | Direction |
|------------|-----------|-----|-----------|
| Onboard LED / Door Lock | Digital | **GPIO 2** | OUT |
| DHT11 | Digital | **GPIO 16** | IN |
| NeoPixel | Digital | **GPIO 17** | OUT |
| LM35 | Analog | **GPIO 34** | IN (ADC1) |
| LDR | Analog | **GPIO 39** | IN (ADC1) |
| Potentiometer | Analog | **GPIO 36** | IN (ADC1) |
| I²C Keypad · RTC · OLED | I²C | SDA / SCL (default 21 / 22) | shared bus |
| TFT Display | SPI | per **TFT_eSPI** `User_Setup.h` | OUT |

> 💡 TFT_eSPI is configured at library level, not sketch level — make sure its `User_Setup.h` matches your board.

---

## 🎹 Keypad map

```
┌──────────┬──────────┬──────────┬──────────┐
│    1     │    2     │    3     │    A     │
│ 🛋️ Living│ 🛏️ Bedrm │ 🍳 Kitchn│ 🌇 Relax │
├──────────┼──────────┼──────────┼──────────┤
│    4     │    5     │    6     │    B     │
│ 🌀  Fan  │ 🎵 Music │ ❄️   AC  │ 🎯 Focus │
├──────────┼──────────┼──────────┼──────────┤
│    7     │    8     │    9     │    C     │
│ 📺   TV  │ 🔒 Door  │ ⭕ AllOff│ 📖 Read  │
├──────────┼──────────┼──────────┼──────────┤
│    *     │    0     │    #     │    D     │
│ 🎉 Party │ 💤 Sleep │ 🚨 Panic │ ⚪ Deflt │
└──────────┴──────────┴──────────┴──────────┘
```

| Key | Action | Virtual pin echoed |
|-----|--------|---------------------|
| `1` – `3` | Toggle Living / Bedroom / Kitchen lights | V30 – V32 |
| `4` – `7` | Toggle Fan / Music / AC / TV | V33 – V36 |
| `8` | Toggle Door Lock (drives onboard LED) | V37 + V10 |
| `9` | **All devices OFF** | clears V30 – V37 |
| `0` | Sleep mode | V5 = `"Sleep"` |
| `*` | Party mode (rainbow) | V5 = `"Party"` |
| `#` | **Panic** — logs Blynk event, increments alert count | V8 |
| `A` / `B` / `C` / `D` | Relax / Focus / Read / Default | V5 |

---

## 🎨 Scene modes

| Mode | Trigger | NeoPixel colour | Brightness | Behaviour |
|------|---------|-----------------|:----------:|-----------|
| 🌇 **Relax** | `A` · V20 | Warm orange `rgb(255, 120, 30)` | 130 | Static warm light |
| 🎯 **Focus** | `B` · V21 | Pure white `rgb(255, 255, 255)` | 255 | Max brightness |
| 🎉 **Party** | `*` · V22 | Full HSV rainbow | 200 | Hue advances every 80 ms |
| 💤 **Sleep** | `0` · V23 | Dim blue `rgb(30, 80, 255)` | 25 | Gentle night light |
| 📖 **Read** | `C` · V24 | Warm white `rgb(255, 220, 130)` | 240 | Clear but comfortable |
| ⚪ **Default** | `D` · V25 | Last user colour | Last | Free control |
| 🚨 **Emergency** | `#` · V26 | Red blink | 255 | Onboard LED + NeoPixel blink 500 ms · panic logged to Blynk |

Each mode write sets the header bar colour on the TFT and updates `V5` so the phone and web dashboard reflect the change within one polling tick.

---

## 🛰️ Virtual pin reference

### Telemetry — ESP32 → Cloud (read-only for clients)

| Pin | Value | Unit |
|-----|-------|------|
| `V0` | DHT11 temperature | °C |
| `V1` | DHT11 humidity | % |
| `V2` | LDR raw | 0 – 4095 |
| `V3` | Potentiometer raw | 0 – 4095 |
| `V4` | LM35 temperature | °C |
| `V5` | Active mode | string |
| `V6` | Last keypad char | char |
| `V7` | Last event description | string |
| `V8` | Alert count | int |
| `V9` | Uptime | `HH:MM:SS` |

### Controls — Cloud → ESP32 (writable from clients)

| Pin | Control | Type |
|-----|---------|------|
| `V10` | Door lock / onboard LED | 0 or 1 |
| `V11` | NeoPixel brightness | 0 – 255 |
| `V12` | NeoPixel colour | zeRGBa `[R, G, B]` |
| `V13` | TFT message text | ≤ 63 chars |
| `V14` | Temp alert threshold | °C (float) |
| `V15` | Auto-dim enable | 0 or 1 |

### Mode triggers — Cloud → ESP32

| Pin | Mode |
|-----|------|
| `V20` | Relax |
| `V21` | Focus |
| `V22` | Party |
| `V23` | Sleep |
| `V24` | Read |
| `V25` | Default |
| `V26` | Panic |

### Device states — mirrored both ways

| Pin | Device | Keypad | Side-effect |
|-----|--------|:------:|-------------|
| `V30` | Living Room Lights | `1` | Sets NeoPixel to warm white |
| `V31` | Bedroom Lights | `2` | Sets NeoPixel to blue |
| `V32` | Kitchen Lights | `3` | Sets NeoPixel to bright white |
| `V33` | Fan | `4` | State only |
| `V34` | Music | `5` | State only |
| `V35` | AC | `6` | State only |
| `V36` | TV | `7` | State only |
| `V37` | Door Lock | `8` | Drives onboard LED + mirrors to V10 |

---

## 🌐 Web dashboard

`dashboard.html` is a **single file** — open it in any modern browser and it connects straight to Blynk's REST API. No build, no bundler, no server.

### What's in it

| Panel | Shows |
|-------|-------|
| **Header** | Connection status dot · uptime · current mode badge |
| **Sensor strip** | Temp · humidity · LM35 · LDR (with bar) · potentiometer (with bar) |
| **Scene modes** | 7 mode buttons — highlights the active one |
| **NeoPixel** | Live glowing preview orb · HTML5 colour picker · brightness slider |
| **Devices** | 8 tap-to-toggle cards with glow-on-active states · **All Off** kill-switch |
| **Controls** | TFT message input · temperature threshold slider · auto-dim switch |
| **Telemetry** | Last key pressed · alert count · uptime · de-duplicated event log (max 50, shows last 12) |

### How it talks to Blynk

Three independent polling loops run at different cadences so each region of the UI feels "live" without hammering the API:

| Loop | Interval | Pulls |
|------|:--------:|-------|
| `pollConnection` | 5 s | `isHardwareConnected` → online/offline banner |
| `pollSensorsAndMode` | 2 s | V0 – V9 (telemetry, mode, uptime, event) |
| `pollDevicesAndControls` | 2.5 s | V11, V14, V15, V30 – V37 |

### Under the hood

- **State is authoritative** — every render function reads from a single `state` object; the DOM never re-feeds state back.
- **Optimistic UI** — toggles and sliders update locally first, then push to Blynk; if the write fails the UI rolls back.
- **`suppressRenderUntil`** — after a user interaction we ignore polled values for ~1.5 s so the poller can't yank a slider out from under your finger.
- **Event dedupe** — the firmware's `V7` keeps the same string until something new happens; the dashboard dedupes against the last event to stop the log spamming.
- **Debounced writes** — brightness and threshold sliders debounce (150 ms / 300 ms) so dragging them doesn't flood Blynk.
- **XSS-safe** — any Blynk-sourced string is run through `escapeHtml` before hitting `innerHTML`.

---

## 🚀 Getting started

### 1 · Clone the repo

```bash
git clone https://github.com/<your-handle>/commandcenter.git
cd commandcenter
```

### 2 · Fill in your credentials in `smart_room.ino`

```cpp
#define BLYNK_TEMPLATE_ID   "YOUR_BLYNK_TEMPLATE_ID"
#define BLYNK_TEMPLATE_NAME "YOUR_BLYNK_TEMPLATE_NAME"
#define BLYNK_AUTH_TOKEN    "YOUR_BLYNK_AUTH_TOKEN"

char ssid[] = "YOUR_WIFI_SSID";
char pass[] = "YOUR_WIFI_PASSWORD";

unsigned long  ts_channelNumber = YOUR_THINGSPEAK_CHANNEL_ID;
const char*    ts_writeAPIKey   = "YOUR_THINGSPEAK_WRITE_API_KEY";
```

- Grab the Blynk values from **Blynk Console → Developer Zone → My Devices**.
- The ThingSpeak channel ID + write key live under your channel's **API Keys** tab.

> ⚠️ Never commit real tokens. Consider adding `smart_room.ino` secrets to a separate `secrets.h` that's git-ignored.

### 3 · Install the Arduino libraries

In **Arduino IDE → Tools → Manage Libraries…** install:

- `Blynk` (Volodymyr Shymanskyy)
- `TFT_eSPI` (Bodmer) — *and configure `User_Setup.h` for your board!*
- `DHT sensor library` (Adafruit)
- `RTClib` (Adafruit)
- `ACROBOTIC_SSD1306`
- `I2CKeyPad` (Rob Tillaart)
- `ThingSpeak` (MathWorks)
- `Adafruit NeoPixel`

### 4 · Flash the ESP32

1. **Tools → Board → ESP32 Dev Module**
2. Select the correct serial port
3. **Upload** — then open Serial Monitor at **115200** baud
4. You should see `=== CommandCenter starting ===` followed by Wi-Fi + Blynk handshakes

### 5 · Wire up the web dashboard

Open `dashboard.html` and replace the placeholder:

```js
const BLYNK_TOKEN = "YOUR_BLYNK_AUTH_TOKEN";
```

Double-click the file — it runs straight out of the filesystem. For a persistent URL, drop it behind any static host (GitHub Pages, Netlify, Cloudflare Pages).

### 6 · (Optional) Set the RTC for the first time

Uncomment this line in `setup()` on the first flash, then re-flash without it:

```cpp
// rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
```

---

## 🧠 Engineering notes

A few design choices that aren't obvious from skimming the code:

- **One source of truth per surface.** The firmware holds `deviceState[8]`, Blynk holds the virtual pins, the dashboard holds a `state` object. Every edge writes to its neighbour — no hidden caches.
- **Column-major keymap.** `I2CKeyPad` returns column-wise indices, so the physical 4×4 layout is flattened into `"147*2580369#ABCDNF"` — the `N`/`F` tail maps "no key" / "fault" to benign characters.
- **Mode vs. device separation.** Picking a scene drops you into a mode; toggling a room light drops you back to `M_DEFAULT` so the next brightness/colour tweak sticks.
- **Auto-dim is mode-aware.** It only kicks in when `currentMode == M_DEFAULT`, so Relax/Read/Sleep never get silently overridden by the LDR.
- **Temp alerts are rate-limited.** Even if the sensor stays above threshold, `Blynk.logEvent("temp_alert", …)` fires at most once per 60 s to stay under Blynk's quota.
- **ThingSpeak cadence.** 20 s intervals respect the free tier's 15 s minimum and give ~4320 samples/day — more than enough for a 24 h line chart.

---

## 📂 Project structure

```
commandcenter/
├── smart_room.ino      # ESP32 firmware — sensors, keypad, displays, Blynk, ThingSpeak
├── dashboard.html      # Single-file web dashboard (Tailwind via CDN)
└── README.md           # You are here
```

Only two source files. Everything else — libraries, Tailwind, fonts — is pulled in at build/run time.

---

## 🛠️ Troubleshooting

| Symptom | Likely cause | Fix |
|---------|--------------|-----|
| Dashboard stays "Offline" | Blynk token mismatch | Confirm `BLYNK_TOKEN` in `dashboard.html` matches `BLYNK_AUTH_TOKEN` in `smart_room.ino` |
| TFT is white / garbled | `TFT_eSPI` `User_Setup.h` wrong | Pick the matching preset for your board and re-compile |
| Keypad presses ignored | Wrong I²C address | Run an I²C scanner; default here is `0x3D` |
| RTC reads `2000-01-01` | Battery dead or first flash | Uncomment the `rtc.adjust(...)` line once, flash, remove it, flash again |
| ThingSpeak returns `-401` | Wrong write key | Re-copy the key from **Channel → API Keys** |
| Serial spam `[ WiFi: ...]` retries | Wrong SSID/pass or 5 GHz network | ESP32 only speaks 2.4 GHz — check your AP |

---

## 📜 License

Released under the [MIT License](LICENSE) — use it, fork it, tinker with it.

<br />

<div align="center">

*Built with caffeine, solder, and the occasional `while(1);`*

</div>
