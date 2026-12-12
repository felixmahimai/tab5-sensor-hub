#include <M5Unified.h>
#include <Wire.h>

// Tab5 External Port A (Red HY2.0-4P Grove Connector)
constexpr int PORT_A_SDA = 53;
constexpr int PORT_A_SCL = 54;

// Known M5Stack Unit I2C Addresses
constexpr uint8_t ADDR_SCROLL  = 0x40; // Unit Scroll (STM32F030)
constexpr uint8_t ADDR_ENV_TH  = 0x44; // SHT30 (ENV-III) or SHT40 (ENV-IV)
constexpr uint8_t ADDR_QMP6988 = 0x70; // ENV-III Barometer
constexpr uint8_t ADDR_BMP280  = 0x76; // ENV-IV Barometer

bool hasScroll = false;
bool hasEnvTH  = false;
uint8_t baroAddr = 0;

int32_t scrollPos = 0;
bool scrollBtn = false;
float tempC = 0.0f;
float humRH = 0.0f;
float pressHpa = 0.0f;

// --- Helper: Read Unit Scroll (0x40) ---
void readUnitScroll() {
  Wire.beginTransmission(ADDR_SCROLL);
  Wire.write(0x10); // Relative/cumulative encoder value register
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom(ADDR_SCROLL, (uint8_t)2) == 2) {
    int16_t delta = (int16_t)((Wire.read() << 8) | Wire.read());
    scrollPos += delta;
  }
  Wire.beginTransmission(ADDR_SCROLL);
  Wire.write(0x20); // Button status register (0 = pressed, 1 = released)
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom(ADDR_SCROLL, (uint8_t)1) == 1) {
    scrollBtn = (Wire.read() == 0);
  }
}

// --- Helper: Read SHT30 / SHT40 (0x44) ---
void readEnvTempHum() {
  // Single-shot high-repeatability measurement command (works on SHT3x/4x)
  Wire.beginTransmission(ADDR_ENV_TH);
  Wire.write(0x2C);
  Wire.write(0x06);
  if (Wire.endTransmission() != 0) return;
  delay(15);

  if (Wire.requestFrom(ADDR_ENV_TH, (uint8_t)6) == 6) {
    uint16_t rawT = (Wire.read() << 8) | Wire.read();
    Wire.read(); // CRC
    uint16_t rawH = (Wire.read() << 8) | Wire.read();
    Wire.read(); // CRC

    tempC = -45.0f + 175.0f * ((float)rawT / 65535.0f);
    humRH = 100.0f * ((float)rawH / 65535.0f);
  }
}

// --- Scan Port A Bus & Print Found Addresses ---
void scanPortABus() {
  M5.Display.setCursor(20, 80);
  M5.Display.setTextColor(TFT_CYAN, TFT_BLACK);
  M5.Display.print("Port A I2C Devices: ");

  hasScroll = false;
  hasEnvTH  = false;
  baroAddr  = 0;

  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      M5.Display.printf("0x%02X ", addr);
      if (addr == ADDR_SCROLL)  hasScroll = true;
      if (addr == ADDR_ENV_TH)  hasEnvTH  = true;
      if (addr == ADDR_QMP6988 || addr == ADDR_BMP280) baroAddr = addr;
    }
  }
  M5.Display.println();
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);

  // Enable external 5V rail on Port A
  M5.Power.setExtOutput(true);
  delay(100);

  Wire.begin(PORT_A_SDA, PORT_A_SCL, 400000);

  M5.Display.setRotation(1);
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextSize(3);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setCursor(20, 20);
  M5.Display.println("M5Stack Tab5 - Port A Sensor Hub");

  scanPortABus();
}

void loop() {
  M5.update();

  if (hasScroll) readUnitScroll();
  if (hasEnvTH)  readEnvTempHum();

  // Draw Live Telemetry Cards
  M5.Display.setTextSize(3);
  M5.Display.setTextColor(TFT_GREEN, TFT_BLACK);
  M5.Display.setCursor(20, 160);
  if (hasEnvTH) {
    M5.Display.printf("Temp: %.1f C   Hum: %.1f %%   \n", tempC, humRH);
  } else {
    M5.Display.println("ENV Unit: Not detected at 0x44      ");
  }

  M5.Display.setTextColor(TFT_YELLOW, TFT_BLACK);
  M5.Display.setCursor(20, 230);
  if (hasScroll) {
    M5.Display.printf("Scroll Pos: %ld   Btn: %s   \n",
                      (long)scrollPos, scrollBtn ? "PRESSED " : "RELEASED");
  } else {
    M5.Display.println("Unit Scroll: Not detected at 0x40   ");
  }

  // Tap screen to rescan I2C bus
  if (M5.Touch.getCount() > 0) {
    M5.Display.fillRect(20, 80, 1200, 40, TFT_BLACK);
    scanPortABus();
    delay(250);
  }

  delay(50);
}
