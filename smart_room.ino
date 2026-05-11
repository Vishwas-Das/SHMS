// =====================================================================
// CommandCenter — Smart Weather + Room Control System
// ESP32 + DHT11 + LM35 + LDR + POT + RTC + TFT + OLED + KEYPAD + NEOPIXEL
// Blynk (live two-way control) + ThingSpeak (historical analytics)
// =====================================================================
// Keypad map:
//   1 = Living Room Lights (warm white NeoPixel)
//   2 = Bedroom Lights (blue NeoPixel)
//   3 = Kitchen Lights (bright white NeoPixel)
//   4 = Fan           5 = Music        6 = AC
//   7 = TV            8 = Door Lock (onboard LED)
//   9 = All Off       0 = Sleep Mode
//   * = Party Mode    # = Panic / Emergency
//   A = Relax Mode    B = Focus Mode
//   C = Read Mode     D = Default Mode
// =====================================================================

#define BLYNK_PRINT Serial
#define BLYNK_TEMPLATE_ID   "YOUR_BLYNK_TEMPLATE_ID"
#define BLYNK_TEMPLATE_NAME "YOUR_BLYNK_TEMPLATE_NAME"
#define BLYNK_AUTH_TOKEN    "YOUR_BLYNK_AUTH_TOKEN"

// ---------- Libraries ----------
#include <SPI.h>
#include <TFT_eSPI.h>
#include <DHT.h>
#include <Wire.h>
#include "RTClib.h"
#include "ACROBOTIC_SSD1306.h"
#include "I2CKeyPad.h"
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include "ThingSpeak.h"
#include <Adafruit_NeoPixel.h>

// ---------- Credentials ----------
char auth[] = BLYNK_AUTH_TOKEN;
char ssid[] = "YOUR_WIFI_SSID";
char pass[] = "YOUR_WIFI_PASSWORD";

unsigned long  ts_channelNumber = YOUR_THINGSPEAK_CHANNEL_ID;
const char*    ts_writeAPIKey   = "YOUR_THINGSPEAK_WRITE_API_KEY";

// ---------- Pins ----------
#define LED_PIN       2
#define DHTPIN        16
#define DHTTYPE       DHT11
#define LM35_PIN      34
#define LDR_PIN       39
#define POT_PIN       36
#define NEOPIXEL_PIN  17
#define NUM_PIXELS    1

const uint8_t KEYPAD_ADDRESS = 0x3D;

// ---------- Objects ----------
DHT                  dht(DHTPIN, DHTTYPE);
RTC_DS1307           rtc;
TFT_eSPI             tft = TFT_eSPI();
I2CKeyPad            keyPad(KEYPAD_ADDRESS);
Adafruit_NeoPixel    strip(NUM_PIXELS, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);
WiFiClient           wifiClient;
BlynkTimer           timer;

// ---------- Modes ----------
enum Mode { M_DEFAULT, M_RELAX, M_FOCUS, M_PARTY, M_SLEEP, M_READ, M_EMERGENCY };
Mode currentMode = M_DEFAULT;

const char* modeName(Mode m) {
  switch (m) {
    case M_RELAX:     return "Relax";
    case M_FOCUS:     return "Focus";
    case M_PARTY:     return "Party";
    case M_SLEEP:     return "Sleep";
    case M_READ:      return "Read";
    case M_EMERGENCY: return "EMERGENCY";
    default:          return "Default";
  }
}

// ---------- State ----------
uint8_t  currentR = 255, currentG = 255, currentB = 255;
uint8_t  currentBrightness = 120;
bool     ledState = false;
bool     autoDimEnabled = true;
float    tempThreshold  = 32.0;  // default alert threshold (°C)
int      alertCount     = 0;
char     lastKeyChar    = 'N';
char     tftMessage[64] = "Welcome!";
String   lastEvent      = "System boot";

// Device states (for Blynk virtual rooms)
bool deviceState[8] = {false}; // 0=LivingLights 1=Bedroom 2=Kitchen 3=Fan 4=Music 5=AC 6=TV 7=Door

// Animation state
uint16_t partyHue = 0;
bool     emergencyBlink = false;

// Keypad map (column-wise indexing from I2CKeyPad)
const char keyMap[] = "147*2580369#ABCDNF";
char lastKeyState = 'N';

// Float sensor readings (live)
float lastTemp = 0, lastHum = 0, lastLm35 = 0;
int   lastLdr  = 0, lastPot  = 0;

unsigned long bootMillis = 0;

// =====================================================================
// NeoPixel control
// =====================================================================
void renderNeoPixel() {
  if (currentMode == M_PARTY) {
    strip.setPixelColor(0, strip.ColorHSV(partyHue, 255, 255));
  } else if (currentMode == M_EMERGENCY) {
    if (emergencyBlink) strip.setPixelColor(0, strip.Color(255, 0, 0));
    else                strip.setPixelColor(0, 0);
  } else {
    strip.setPixelColor(0, strip.Color(currentR, currentG, currentB));
  }
  strip.setBrightness(currentBrightness);
  strip.show();
}

// =====================================================================
// Mode switching
// =====================================================================
void setMode(Mode m) {
  currentMode = m;
  switch (m) {
    case M_RELAX:
      currentR = 255; currentG = 120; currentB = 30;
      currentBrightness = 130;
      break;
    case M_FOCUS:
      currentR = 255; currentG = 255; currentB = 255;
      currentBrightness = 255;
      break;
    case M_PARTY:
      currentBrightness = 200;
      break;
    case M_SLEEP:
      currentR = 30; currentG = 80; currentB = 255;
      currentBrightness = 25;
      break;
    case M_READ:
      currentR = 255; currentG = 220; currentB = 130;
      currentBrightness = 240;
      break;
    case M_EMERGENCY:
      currentBrightness = 255;
      break;
    case M_DEFAULT:
      // keep current color
      break;
  }
  renderNeoPixel();
  Blynk.virtualWrite(V5, modeName(m));
  lastEvent = String("Mode: ") + modeName(m);
  Blynk.virtualWrite(V7, lastEvent);
  drawTFT();
}

void setLightColor(int lightNum, bool on) {
  // 0=Living, 1=Bedroom, 2=Kitchen
  currentMode = M_DEFAULT;
  if (on) {
    if      (lightNum == 0) { currentR = 255; currentG = 200; currentB = 120; }
    else if (lightNum == 1) { currentR = 50;  currentG = 100; currentB = 255; }
    else if (lightNum == 2) { currentR = 255; currentG = 255; currentB = 255; }
    currentBrightness = 180;
  } else {
    // check if any other light still on
    bool anyOn = false;
    for (int i = 0; i < 3; i++) {
      if (i != lightNum && deviceState[i]) {
        setLightColor(i, true);
        anyOn = true;
        break;
      }
    }
    if (!anyOn) {
      currentR = currentG = currentB = 0;
    }
  }
  renderNeoPixel();
}

void allOff() {
  currentMode = M_DEFAULT;
  for (int i = 0; i < 8; i++) {
    deviceState[i] = false;
    Blynk.virtualWrite(V30 + i, 0);
  }
  currentR = currentG = currentB = 0;
  currentBrightness = 0;
  ledState = false;
  digitalWrite(LED_PIN, LOW);
  Blynk.virtualWrite(V10, 0);
  renderNeoPixel();
  lastEvent = "All devices OFF";
  Blynk.virtualWrite(V7, lastEvent);
  drawTFT();
}

// =====================================================================
// Device toggles (from keypad 1-8)
// =====================================================================
void toggleDevice(int deviceIdx) {
  deviceState[deviceIdx] = !deviceState[deviceIdx];
  Blynk.virtualWrite(V30 + deviceIdx, deviceState[deviceIdx] ? 1 : 0);

  const char* names[] = {"Living", "Bedroom", "Kitchen", "Fan", "Music", "AC", "TV", "Door"};
  lastEvent = String(names[deviceIdx]) + (deviceState[deviceIdx] ? " ON" : " OFF");
  Blynk.virtualWrite(V7, lastEvent);

  if (deviceIdx <= 2) {
    setLightColor(deviceIdx, deviceState[deviceIdx]);
  } else if (deviceIdx == 7) {
    // Door Lock — toggles onboard LED
    ledState = deviceState[7];
    digitalWrite(LED_PIN, ledState ? HIGH : LOW);
    Blynk.virtualWrite(V10, ledState ? 1 : 0);
  }
  drawTFT();
}

// =====================================================================
// Panic
// =====================================================================
void triggerPanic() {
  alertCount++;
  setMode(M_EMERGENCY);
  Blynk.virtualWrite(V8, alertCount);
  Blynk.logEvent("panic", "PANIC BUTTON PRESSED");
  lastEvent = "!! PANIC ALERT !!";
  Blynk.virtualWrite(V7, lastEvent);
}

// =====================================================================
// Keypad handling
// =====================================================================
void handleKey(char k) {
  lastKeyChar = k;
  Blynk.virtualWrite(V6, String(k));
  Serial.print("Key pressed: "); Serial.println(k);

  switch (k) {
    case '1': toggleDevice(0); break; // Living Room Lights
    case '2': toggleDevice(1); break; // Bedroom Lights
    case '3': toggleDevice(2); break; // Kitchen Lights
    case '4': toggleDevice(3); break; // Fan
    case '5': toggleDevice(4); break; // Music
    case '6': toggleDevice(5); break; // AC
    case '7': toggleDevice(6); break; // TV
    case '8': toggleDevice(7); break; // Door Lock
    case '9': allOff(); break;
    case '0': setMode(M_SLEEP); break;
    case '*': setMode(M_PARTY); break;
    case '#': triggerPanic(); break;
    case 'A': setMode(M_RELAX); break;
    case 'B': setMode(M_FOCUS); break;
    case 'C': setMode(M_READ); break;
    case 'D': setMode(M_DEFAULT); break;
  }
}

void scanKeypad() {
  uint8_t idx = keyPad.getKey();
  if (idx < 16) {
    char k = keyMap[idx];
    if (k != lastKeyState) {
      lastKeyState = k;
      handleKey(k);
    }
  } else {
    lastKeyState = 'N';
  }
}

// =====================================================================
// Animations
// =====================================================================
void partyTick() {
  if (currentMode != M_PARTY) return;
  partyHue += 800;
  renderNeoPixel();
}

void emergencyTick() {
  if (currentMode != M_EMERGENCY) return;
  emergencyBlink = !emergencyBlink;
  digitalWrite(LED_PIN, emergencyBlink ? HIGH : LOW);
  renderNeoPixel();
}

// =====================================================================
// Heartbeat (onboard LED pulse when not in a mode that uses it)
// =====================================================================
unsigned long lastHeartbeat = 0;
bool heartbeatBlink = false;
void heartbeatTick() {
  if (currentMode == M_EMERGENCY) return;
  if (deviceState[7]) return; // door lock owns the LED
  heartbeatBlink = !heartbeatBlink;
  // only flash briefly
  if (heartbeatBlink) {
    digitalWrite(LED_PIN, HIGH);
  } else {
    digitalWrite(LED_PIN, LOW);
  }
}

// =====================================================================
// Sensors
// =====================================================================
void readSensors() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (!isnan(t)) lastTemp = t;
  if (!isnan(h)) lastHum  = h;

  int lm35Raw = analogRead(LM35_PIN);
  lastLm35 = (lm35Raw * 3.3 / 4095.0) * 100.0;

  lastLdr = analogRead(LDR_PIN);
  lastPot = analogRead(POT_PIN);
}

void publishToBlynk() {
  readSensors();
  Blynk.virtualWrite(V0, lastTemp);
  Blynk.virtualWrite(V1, lastHum);
  Blynk.virtualWrite(V2, lastLdr);
  Blynk.virtualWrite(V3, lastPot);
  Blynk.virtualWrite(V4, lastLm35);

  // Auto-dim check
  if (autoDimEnabled && currentMode == M_DEFAULT) {
    if (lastLdr < 1000 && currentBrightness > 40) {
      currentBrightness = 40;
      renderNeoPixel();
    }
  }

  // Temp threshold alert
  if (lastTemp > tempThreshold) {
    static unsigned long lastTempAlert = 0;
    if (millis() - lastTempAlert > 60000) { // max once a minute
      lastTempAlert = millis();
      Blynk.logEvent("temp_alert", String("Temperature exceeded ") + tempThreshold + "°C");
      lastEvent = String("Temp alert: ") + lastTemp + "°C";
      Blynk.virtualWrite(V7, lastEvent);
    }
  }
}

void publishToThingSpeak() {
  ThingSpeak.setField(1, lastTemp);
  ThingSpeak.setField(2, lastHum);
  ThingSpeak.setField(3, lastLdr);
  ThingSpeak.setField(4, lastPot);
  int code = ThingSpeak.writeFields(ts_channelNumber, ts_writeAPIKey);
  Serial.print("ThingSpeak response: "); Serial.println(code);
}

// =====================================================================
// TFT display
// =====================================================================
uint16_t modeColor(Mode m) {
  switch (m) {
    case M_RELAX:     return TFT_ORANGE;
    case M_FOCUS:     return TFT_WHITE;
    case M_PARTY:     return TFT_MAGENTA;
    case M_SLEEP:     return TFT_BLUE;
    case M_READ:      return TFT_YELLOW;
    case M_EMERGENCY: return TFT_RED;
    default:          return TFT_CYAN;
  }
}

void drawTFT() {
  DateTime now = rtc.now();
  tft.fillScreen(TFT_BLACK);

  // Header bar
  tft.fillRect(0, 0, 320, 28, modeColor(currentMode));
  tft.setTextColor(TFT_BLACK);
  tft.setTextSize(2);
  tft.setCursor(8, 6);
  tft.print("COMMAND CENTER  [");
  tft.print(modeName(currentMode));
  tft.print("]");

  // Time
  tft.setTextColor(TFT_GREEN);
  tft.setTextSize(2);
  tft.setCursor(10, 40);
  tft.printf("Time: %02d:%02d:%02d", now.hour(), now.minute(), now.second());

  // Temp
  tft.setTextColor(TFT_RED);
  tft.setCursor(10, 70);
  tft.printf("Temp: %.1f C", lastTemp);

  // Humidity
  tft.setTextColor(TFT_CYAN);
  tft.setCursor(10, 95);
  tft.printf("Hum : %.1f %%", lastHum);

  // Light
  tft.setTextColor(TFT_YELLOW);
  tft.setCursor(10, 120);
  tft.printf("Light: %d", lastLdr);

  // Pot
  tft.setTextColor(TFT_WHITE);
  tft.setCursor(10, 145);
  tft.printf("Pot  : %d", lastPot);

  // LM35
  tft.setTextColor(TFT_ORANGE);
  tft.setCursor(10, 170);
  tft.printf("LM35 : %.1f C", lastLm35);

  // Message from Blynk
  tft.setTextColor(TFT_MAGENTA);
  tft.setCursor(10, 200);
  tft.print("Msg: ");
  tft.print(tftMessage);

  // Last key
  tft.setTextColor(TFT_GREENYELLOW);
  tft.setCursor(200, 40);
  tft.print("Key: ");
  tft.print(lastKeyChar);

  // Alerts
  tft.setTextColor(TFT_RED);
  tft.setCursor(200, 70);
  tft.print("Alerts: ");
  tft.print(alertCount);
}

// =====================================================================
// OLED display (always-on clock)
// =====================================================================
void drawOLED() {
  DateTime now = rtc.now();
  oled.setTextXY(0, 0); oled.putString("                ");
  oled.setTextXY(0, 0); oled.putString("CommandCenter");

  oled.setTextXY(2, 0); oled.putString("                ");
  oled.setTextXY(2, 0);
  char tbuf[16];
  snprintf(tbuf, sizeof(tbuf), "%02d:%02d:%02d", now.hour(), now.minute(), now.second());
  oled.putString(tbuf);

  oled.setTextXY(4, 0); oled.putString("                ");
  oled.setTextXY(4, 0);
  char dbuf[16];
  snprintf(dbuf, sizeof(dbuf), "%02d-%02d-%04d", now.day(), now.month(), now.year());
  oled.putString(dbuf);

  oled.setTextXY(6, 0); oled.putString("                ");
  oled.setTextXY(6, 0);
  oled.putString("Mode:");
  oled.putString(modeName(currentMode));
}

void refreshDisplays() {
  drawTFT();
  drawOLED();
}

// =====================================================================
// Blynk handlers (Blynk → ESP32)
// =====================================================================
BLYNK_WRITE(V10) {                                  // LED / Door Lock toggle
  ledState = param.asInt() == 1;
  digitalWrite(LED_PIN, ledState ? HIGH : LOW);
  deviceState[7] = ledState;
  Blynk.virtualWrite(V37, ledState ? 1 : 0);
  lastEvent = ledState ? "Door LOCKED" : "Door UNLOCKED";
  Blynk.virtualWrite(V7, lastEvent);
}

BLYNK_WRITE(V11) {                                  // NeoPixel brightness
  currentBrightness = param.asInt();
  renderNeoPixel();
}

BLYNK_WRITE(V12) {                                  // Color picker (zeRGBa)
  currentR = param[0].asInt();
  currentG = param[1].asInt();
  currentB = param[2].asInt();
  currentMode = M_DEFAULT;
  renderNeoPixel();
  lastEvent = String("Color: ") + currentR + "," + currentG + "," + currentB;
  Blynk.virtualWrite(V7, lastEvent);
}

BLYNK_WRITE(V13) {                                  // Text message to TFT
  String msg = param.asStr();
  strncpy(tftMessage, msg.c_str(), sizeof(tftMessage) - 1);
  tftMessage[sizeof(tftMessage) - 1] = '\0';
  lastEvent = "New message received";
  Blynk.virtualWrite(V7, lastEvent);
  drawTFT();
}

BLYNK_WRITE(V14) {                                  // Temperature threshold
  tempThreshold = param.asFloat();
  Serial.printf("Temp threshold set to %.1f\n", tempThreshold);
}

BLYNK_WRITE(V15) {                                  // Auto-dim enable
  autoDimEnabled = param.asInt() == 1;
}

BLYNK_WRITE(V20) { if (param.asInt() == 1) setMode(M_RELAX);     }
BLYNK_WRITE(V21) { if (param.asInt() == 1) setMode(M_FOCUS);     }
BLYNK_WRITE(V22) { if (param.asInt() == 1) setMode(M_PARTY);     }
BLYNK_WRITE(V23) { if (param.asInt() == 1) setMode(M_SLEEP);     }
BLYNK_WRITE(V24) { if (param.asInt() == 1) setMode(M_READ);      }
BLYNK_WRITE(V25) { if (param.asInt() == 1) setMode(M_DEFAULT);   }
BLYNK_WRITE(V26) { if (param.asInt() == 1) triggerPanic();       }

BLYNK_WRITE(V30) {  // Living Room Lights
  bool v = param.asInt() == 1;
  if (v != deviceState[0]) { deviceState[0] = v; setLightColor(0, v); }
}
BLYNK_WRITE(V31) {  // Bedroom
  bool v = param.asInt() == 1;
  if (v != deviceState[1]) { deviceState[1] = v; setLightColor(1, v); }
}
BLYNK_WRITE(V32) {  // Kitchen
  bool v = param.asInt() == 1;
  if (v != deviceState[2]) { deviceState[2] = v; setLightColor(2, v); }
}
BLYNK_WRITE(V33) { deviceState[3] = param.asInt() == 1; } // Fan
BLYNK_WRITE(V34) { deviceState[4] = param.asInt() == 1; } // Music
BLYNK_WRITE(V35) { deviceState[5] = param.asInt() == 1; } // AC
BLYNK_WRITE(V36) { deviceState[6] = param.asInt() == 1; } // TV
BLYNK_WRITE(V37) {                                        // Door Lock
  bool v = param.asInt() == 1;
  if (v != deviceState[7]) {
    deviceState[7] = v;
    ledState = v;
    digitalWrite(LED_PIN, v ? HIGH : LOW);
    Blynk.virtualWrite(V10, v ? 1 : 0);
  }
}

// Sync Blynk state when app connects
BLYNK_CONNECTED() {
  Blynk.syncVirtual(V10, V11, V12, V13, V14, V15);
  Blynk.virtualWrite(V5, modeName(currentMode));
  Blynk.virtualWrite(V6, String(lastKeyChar));
  Blynk.virtualWrite(V7, lastEvent);
  Blynk.virtualWrite(V8, alertCount);
}

// =====================================================================
// Uptime publish
// =====================================================================
void publishUptime() {
  unsigned long secs = (millis() - bootMillis) / 1000;
  unsigned long h = secs / 3600;
  unsigned long m = (secs % 3600) / 60;
  unsigned long s = secs % 60;
  char buf[16];
  snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu", h, m, s);
  Blynk.virtualWrite(V9, buf);
}

// =====================================================================
// Setup & Loop
// =====================================================================
void setup() {
  Serial.begin(115200);
  Serial.println("=== CommandCenter starting ===");
  bootMillis = millis();

  pinMode(LED_PIN, OUTPUT);
  pinMode(LM35_PIN, INPUT);
  pinMode(LDR_PIN, INPUT);
  pinMode(POT_PIN, INPUT);
  digitalWrite(LED_PIN, LOW);

  // NeoPixel
  strip.begin();
  strip.setBrightness(currentBrightness);
  strip.setPixelColor(0, strip.Color(0, 0, 0));
  strip.show();

  // Displays
  tft.init();
  tft.setRotation(3);
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE);
  tft.setTextSize(2);
  tft.setCursor(10, 10);
  tft.println("Booting CommandCenter...");

  Wire.begin();
  oled.init();
  oled.clearDisplay();
  oled.setTextXY(0, 0); oled.putString("Booting...");

  // RTC
  if (!rtc.begin()) Serial.println("RTC init failed");
  // Uncomment once to set RTC:
  // rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));

  // Keypad
  if (!keyPad.begin()) Serial.println("Keypad init failed");

  // DHT
  dht.begin();

  // WiFi + Blynk
  tft.setCursor(10, 40);
  tft.println("Connecting WiFi...");
  Blynk.begin(auth, ssid, pass);

  // ThingSpeak
  ThingSpeak.begin(wifiClient);

  // Initial read
  readSensors();

  // Timers
  timer.setInterval(2000L, publishToBlynk);      // push sensors to Blynk every 2s
  timer.setInterval(20000L, publishToThingSpeak); // ThingSpeak every 20s (min allowed: 15s)
  timer.setInterval(2000L, refreshDisplays);      // refresh TFT+OLED every 2s
  timer.setInterval(50L,  scanKeypad);            // keypad scan 20 Hz
  timer.setInterval(80L,  partyTick);             // party animation
  timer.setInterval(500L, emergencyTick);         // emergency blink
  timer.setInterval(1000L, heartbeatTick);        // heartbeat
  timer.setInterval(5000L, publishUptime);        // uptime every 5s

  // Initial draw
  lastEvent = "System online";
  Blynk.virtualWrite(V7, lastEvent);
  refreshDisplays();
}

void loop() {
  Blynk.run();
  timer.run();
}
