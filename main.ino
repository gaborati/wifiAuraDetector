/*
  WiFi Aura
  ---------
  Live WiFi signal-strength visualization on an ESP32 + I2C OLED display.

  Nearby WiFi networks are shown as dots on the screen:
    - each network gets a FIXED angle, derived from its SSID
      (so it always shows up in the same spot, not jumping around every frame)
    - distance from the center depends on signal strength (RSSI):
      stronger signal = closer to the center
    - pulsing rings expand outward from the center; their speed depends on
      the strongest signal currently detected (stronger signal = faster "breathing")

  Required libraries (install via Library Manager):
    - Adafruit GFX Library
    - Adafruit SH110X   (this display uses the SH1106 driver, not SSD1306)

  Wiring (default):
    OLED VCC -> 3.3V
    OLED GND -> GND
    OLED SDA -> GPIO21
    OLED SCK -> GPIO22
*/

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <WiFi.h>

// ---------- SETTINGS ----------

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_I2C_ADDR 0x3C   // if this doesn't work, try 0x3D

Adafruit_SH1106G display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

const unsigned long SCAN_INTERVAL_MS = 4000;   // how often a new scan is started
const int MAX_NETWORKS_SHOWN = 8;              // max number of networks drawn

const int CENTER_X = 64;
const int CENTER_Y = 32;
const int MAX_RADIUS = 28;   // max radius, fitted to the screen
const int MIN_RADIUS = 6;    // distance from center for the strongest possible signal

const int RSSI_STRONG = -30; // stronger than this -> essentially at the center
const int RSSI_WEAK   = -90; // weaker than this -> at the edge

const unsigned long PULSE_PERIOD_MIN_MS = 900;   // fastest pulse (strong signal)
const unsigned long PULSE_PERIOD_MAX_MS = 2600;  // slowest pulse (weak signal / no networks)
const int PULSE_COUNT = 3;                       // number of simultaneous, staggered waves

// ---------- STATE ----------

struct NetPoint {
  float angle;   // radians, derived from the SSID, stays fixed
  float dist;    // current distance from center, based on RSSI
  int rssi;
};

NetPoint points[MAX_NETWORKS_SHOWN];
int pointCount = 0;

int strongestRssi = RSSI_WEAK;
unsigned long lastScanStart = 0;
bool scanRunning = false;

// ---------- HELPER FUNCTIONS ----------

// Simple, stable hash function: SSID -> angle between 0 and 360 degrees
float ssidToAngle(const String& ssid) {
  uint32_t hash = 2166136261u;
  for (size_t i = 0; i < ssid.length(); i++) {
    hash ^= (uint8_t)ssid[i];
    hash *= 16777619u;
  }
  int deg = hash % 360;
  return deg * PI / 180.0;
}

float rssiToDist(int rssi) {
  rssi = constrain(rssi, RSSI_WEAK, RSSI_STRONG);
  float t = (float)(rssi - RSSI_WEAK) / (float)(RSSI_STRONG - RSSI_WEAK); // 0..1
  return MAX_RADIUS - t * (MAX_RADIUS - MIN_RADIUS);
}

void startScan() {
  WiFi.scanNetworks(true /* async */, false /* show hidden */);
  scanRunning = true;
  lastScanStart = millis();
}

void collectScanResults() {
  int n = WiFi.scanComplete();
  if (n < 0) return; // -1: still running, -2: not started

  pointCount = min(n, MAX_NETWORKS_SHOWN);
  strongestRssi = RSSI_WEAK;

  for (int i = 0; i < pointCount; i++) {
    String ssid = WiFi.SSID(i);
    int rssi = WiFi.RSSI(i);

    points[i].angle = ssidToAngle(ssid.length() > 0 ? ssid : String(WiFi.BSSIDstr(i)));
    points[i].dist = rssiToDist(rssi);
    points[i].rssi = rssi;

    if (rssi > strongestRssi) strongestRssi = rssi;
  }

  WiFi.scanDelete();
  scanRunning = false;
}

unsigned long pulsePeriodFromRssi() {
  int rssi = constrain(strongestRssi, RSSI_WEAK, RSSI_STRONG);
  float t = (float)(rssi - RSSI_WEAK) / (float)(RSSI_STRONG - RSSI_WEAK); // 0..1
  return PULSE_PERIOD_MAX_MS - (unsigned long)(t * (PULSE_PERIOD_MAX_MS - PULSE_PERIOD_MIN_MS));
}

void drawPulses() {
  unsigned long period = pulsePeriodFromRssi();
  unsigned long now = millis();

  for (int i = 0; i < PULSE_COUNT; i++) {
    unsigned long offset = (period / PULSE_COUNT) * i;
    unsigned long phase = (now + offset) % period;
    float t = (float)phase / (float)period; // 0..1
    int radius = (int)(t * MAX_RADIUS);
    if (radius > 0) {
      display.drawCircle(CENTER_X, CENTER_Y, radius, SH110X_WHITE);
    }
  }
}

void drawPoints() {
  for (int i = 0; i < pointCount; i++) {
    int x = CENTER_X + (int)(cos(points[i].angle) * points[i].dist);
    int y = CENTER_Y + (int)(sin(points[i].angle) * points[i].dist * 0.5); // flattened ellipse to fit the screen

    if (x < 0 || x >= SCREEN_WIDTH || y < 0 || y >= SCREEN_HEIGHT) continue;

    // stronger signal = bigger, filled dot
    if (points[i].rssi > -55) {
      display.fillCircle(x, y, 2, SH110X_WHITE);
    } else {
      display.drawPixel(x, y, SH110X_WHITE);
    }
  }
}

void drawCenterDot() {
  display.fillCircle(CENTER_X, CENTER_Y, 2, SH110X_WHITE);
}

// ---------- MAIN PROGRAM ----------

void setup() {
  Serial.begin(115200);
  delay(1000);

  Wire.begin(21, 22); // SDA, SCK

  if (!display.begin(OLED_I2C_ADDR, true)) {
    Serial.println("OLED not found! Check wiring / address.");
    while (true) { delay(1000); }
  }

  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("WiFi Aura");
  display.println("starting...");
  display.display();

  WiFi.mode(WIFI_STA);
  WiFi.disconnect(); // we don't connect to anything, just scan

  startScan();
}

void loop() {
  if (scanRunning) {
    collectScanResults();
  }

  if (!scanRunning && millis() - lastScanStart >= SCAN_INTERVAL_MS) {
    startScan();
  }

  display.clearDisplay();
  drawPulses();
  drawPoints();
  drawCenterDot();
  display.display();

  delay(30); // roughly 33 fps, smooth animation
}
