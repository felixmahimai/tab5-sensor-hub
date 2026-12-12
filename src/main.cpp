#include <M5Unified.h>
#include <Wire.h>

// Tab5 External Port A (Red HY2.0-4P Grove Connector)
constexpr int PORT_A_SDA = 53;
constexpr int PORT_A_SCL = 54;

// I2C Addresses
constexpr uint8_t ADDR_PAHUB   = 0x70; // PCA9548A / TCA9548A Multiplexer
constexpr uint8_t ADDR_SCROLL  = 0x40; // Unit Scroll
constexpr uint8_t ADDR_ENV_TH  = 0x44; // SHT30 (ENV-III) / SHT40 (ENV-IV)

bool hasPaHub  = false;
int8_t chScroll = -1;
int8_t chEnvTH  = -1;

int32_t scrollPos = 0;
bool scrollBtn    = false;
float tempC       = 0.0f;
float humRH       = 0.0f;

// Select active channel (0-5) on PaHUB (0x70)
void selectPaHubChannel(int8_t ch) {
  if (!hasPaHub || ch < 0 || ch > 7) return;
  Wire.beginTransmission(ADDR_PAHUB);
  Wire.write(1 << ch);
  Wire.endTransmission();
}

void readUnitScroll() {
  selectPaHubChannel(chScroll);
  Wire.beginTransmission(ADDR_SCROLL);
  Wire.write(0x10);
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom(ADDR_SCROLL, (uint8_t)2) == 2) {
    int16_t delta = (int16_t)((Wire.read() << 8) | Wire.read());
    scrollPos += delta;
  }
  Wire.beginTransmission(ADDR_SCROLL);
  Wire.write(0x20);
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom(ADDR_SCROLL, (uint8_t)1) == 1) {
    scrollBtn = (Wire.read() == 0);
  }
}

void readEnvTempHum() {
  selectPaHubChannel(chEnvTH);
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

void scanPaHubChannels() {
  M5.Display.fillRect(20, 75, 1200, 120, TFT_BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setTextColor(TFT_CYAN, TFT_BLACK);

  chScroll = -1;
  chEnvTH  = -1;

  Wire.beginTransmission(ADDR_PAHUB);
  hasPaHub = (Wire.endTransmission() == 0);

  if (!hasPaHub) {
    M5.Display.setCursor(20, 80);
    M5.Display.println("PaHUB (0x70) not found on Port A");
    return;
  }

  M5.Display.setCursor(20, 75);
  M5.Display.println("PaHUB (0x70) Active - Scanning Channels:");

  for (uint8_t ch = 0; ch < 6; ch++) {
    selectPaHubChannel(ch);
    M5.Display.setCursor(20, 105 + (ch * 22));
    M5.Display.printf("CH %d: ", ch);

    bool foundAny = false;
    for (uint8_t addr = 1; addr < 127; addr++) {
      if (addr == ADDR_PAHUB) continue; // Skip PaHUB itself
      Wire.beginTransmission(addr);
      if (Wire.endTransmission() == 0) {
        M5.Display.printf("0x%02X ", addr);
        foundAny = true;
        if (addr == ADDR_SCROLL) chScroll = ch;
        if (addr == ADDR_ENV_TH) chEnvTH  = ch;
      }
    }
    if (!foundAny) M5.Display.print("--");
  }
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);

  M5.Power.setExtOutput(true);
  delay(100);

  Wire.begin(PORT_A_SDA, PORT_A_SCL, 400000);

  M5.Display.setRotation(1);
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextSize(3);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setCursor(20, 20);
  M5.Display.println("M5Stack Tab5 - PaHUB Sensor Hub");

  scanPaHubChannels();
}

void loop() {
  M5.update();

  if (chEnvTH >= 0)  readEnvTempHum();
  if (chScroll >= 0) readUnitScroll();

  M5.Display.setTextSize(3);
  M5.Display.setTextColor(TFT_GREEN, TFT_BLACK);
  M5.Display.setCursor(20, 260);
  if (chEnvTH >= 0) {
    M5.Display.printf("CH%d ENV -> Temp: %.1f C  Hum: %.1f %%   \n", chEnvTH, tempC, humRH);
  } else {
    M5.Display.println("ENV Unit (0x44): Not found on CH0-5   ");
  }

  M5.Display.setTextColor(TFT_YELLOW, TFT_BLACK);
  M5.Display.setCursor(20, 315);
  if (chScroll >= 0) {
    M5.Display.printf("CH%d Scroll -> Pos: %ld  Btn: %s   \n",
                      chScroll, (long)scrollPos, scrollBtn ? "PRESSED " : "RELEASED");
  } else {
    M5.Display.println("Unit Scroll (0x40): Not found on CH0-5");
  }

  if (M5.Touch.getCount() > 0) {
    scanPaHubChannels();
    delay(250);
  }

  delay(50);
}
