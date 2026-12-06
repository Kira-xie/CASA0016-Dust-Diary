/*
 * Dust Diary - V2
 * CASA0016 - Connected Sensor Systems
 *
 * Dual optical sensor comparison
 *
 * Hardware:
 * Arduino UNO R3
 * LDR              -> A0
 * White LED        -> D4
 * NeoPixel DIN     -> D6
 * OLED SDA         -> A4
 * OLED SCL         -> A5
 * BH1750 SDA       -> SDA
 * BH1750 SCL       -> SCL
 * BH1750 ADDR      -> GND
 *
 * V2 Features:
 * - LDR optical sensing
 * - BH1750 digital light sensing
 * - Dual sensor comparison
 * - Ambient light compensation
 * - Continuous OLED display
 * - Four expressive OLED faces
 * - NeoPixel dust level feedback
 * - Serial Monitor experimental data
 *
 * OLED and NeoPixel are controlled by LDR.
 * BH1750 is used for experimental comparison.
 */

#include <Wire.h>
#include <BH1750.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_NeoPixel.h>
#include <math.h>

// ========================================
// 1. Hardware configuration
// ========================================

const int LDR_PIN = A0;
const int LED_PIN = 4;
const int NEOPIXEL_PIN = 6;

const int NUM_PIXELS = 8;
const int PIXEL_BRIGHTNESS = 25;

// NeoPixel

Adafruit_NeoPixel pixels(
  NUM_PIXELS,
  NEOPIXEL_PIN,
  NEO_GRB + NEO_KHZ800
);

// OLED

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  -1
);

// BH1750

#define BH1750_ADDRESS 0x23

BH1750 lightMeter(BH1750_ADDRESS);

bool oledReady = false;
bool bh1750Ready = false;

// ========================================
// 2. Measurement configuration
// ========================================

// Preserve V2 measurement settings

const int SAMPLE_COUNT = 20;

const unsigned long SETTLE_TIME = 3000;
const unsigned long DISPLAY_TIME = 3000;

// Temporary LDR reference values

const float CLEAN_SIGNAL = 5.0;
const float DUSTY_SIGNAL = 70.0;

const float NOISE_THRESHOLD = 3.0;

// ========================================
// 3. Measurement variables
// ========================================

float ldrOff = 0.0;
float ldrOn = 0.0;
float ldrSignal = 0.0;

float bhOff = NAN;
float bhOn = NAN;
float bhSignal = NAN;

float dustLevel = 0.0;

int mood = 0;

unsigned long measurementNumber = 0;

// ========================================
// 4. Read average LDR value
// ========================================

float readLDR() {

  long total = 0;

  for (int i = 0; i < SAMPLE_COUNT; i++) {

    total += analogRead(LDR_PIN);

    delay(5);
  }

  return total / (float)SAMPLE_COUNT;
}

// ========================================
// 5. Read BH1750
// ========================================

float readBH1750() {

  if (!bh1750Ready) {

    return NAN;
  }

  float lux = lightMeter.readLightLevel();

  // Reject invalid or potentially saturated readings

  if (isnan(lux) ||
      lux < 0.0 ||
      lux >= 27300.0) {

    return NAN;
  }

  return lux;
}

// ========================================
// 6. Dual sensor optical measurement
// ========================================

void measureDust() {

  // Turn off NeoPixel during sensing

  pixels.clear();
  pixels.show();

  // OLED remains continuously visible

  // --------------------------------------
  // Measure ambient light: LED OFF
  // --------------------------------------

  digitalWrite(LED_PIN, LOW);

  delay(SETTLE_TIME);

  ldrOff = readLDR();

  bhOff = readBH1750();

  // --------------------------------------
  // Measure reflected light: LED ON
  // --------------------------------------

  digitalWrite(LED_PIN, HIGH);

  delay(SETTLE_TIME);

  ldrOn = readLDR();

  bhOn = readBH1750();

  // Turn off detection LED

  digitalWrite(LED_PIN, LOW);

  // --------------------------------------
  // Calculate optical signals
  // --------------------------------------

  ldrSignal = ldrOn - ldrOff;

  if (!isnan(bhOff) && !isnan(bhOn)) {

    bhSignal = bhOn - bhOff;

  } else {

    bhSignal = NAN;
  }

  measurementNumber++;
}

// ========================================
// 7. Calculate relative dust index
// ========================================

float calculateDustLevel(float signal) {

  float level =
    (signal - CLEAN_SIGNAL) /
    (DUSTY_SIGNAL - CLEAN_SIGNAL)
    * 100.0;

  // Ignore small variations near baseline

  if (fabs(signal - CLEAN_SIGNAL)
      <= NOISE_THRESHOLD) {

    level = 0.0;
  }

  return constrain(
    level,
    0.0,
    100.0
  );
}

// ========================================
// 8. Determine emotional state
// ========================================

int getMood(float level) {

  if (level < 25.0) {

    return 0;

  } else if (level < 50.0) {

    return 1;

  } else if (level < 75.0) {

    return 2;

  } else {

    return 3;
  }
}

// ========================================
// 9. NeoPixel feedback
// ========================================

void showDustLights(float level, int state) {

  int litPixels = ceil(
    level * NUM_PIXELS / 100.0
  );

  // Keep one green LED when clean

  litPixels = constrain(
    litPixels,
    1,
    NUM_PIXELS
  );

  uint32_t colour;

  switch (state) {

    case 0:

      // Green

      colour = pixels.Color(0, 255, 0);

      break;

    case 1:

      // Yellow

      colour = pixels.Color(255, 180, 0);

      break;

    case 2:

      // Orange

      colour = pixels.Color(255, 70, 0);

      break;

    default:

      // Red

      colour = pixels.Color(255, 0, 0);

      break;
  }

  pixels.clear();

  for (int i = 0; i < litPixels; i++) {

    pixels.setPixelColor(i, colour);
  }

  pixels.show();
}

// ========================================
// 10. OLED happy face
// ========================================

void drawHappyFace() {

  // Left eye

  display.drawLine(
    29, 31, 35, 23, SSD1306_WHITE
  );

  display.drawLine(
    35, 23, 41, 23, SSD1306_WHITE
  );

  display.drawLine(
    41, 23, 47, 31, SSD1306_WHITE
  );

  // Right eye

  display.drawLine(
    81, 31, 87, 23, SSD1306_WHITE
  );

  display.drawLine(
    87, 23, 93, 23, SSD1306_WHITE
  );

  display.drawLine(
    93, 23, 99, 31, SSD1306_WHITE
  );

  // Smile

  display.drawLine(
    53, 39, 59, 45, SSD1306_WHITE
  );

  display.drawLine(
    59, 45, 69, 45, SSD1306_WHITE
  );

  display.drawLine(
    69, 45, 75, 39, SSD1306_WHITE
  );
}

// ========================================
// 11. OLED neutral face
// ========================================

void drawNeutralFace() {

  // Left eye

  display.fillRoundRect(
    32, 20, 12, 17, 5,
    SSD1306_WHITE
  );

  // Right eye

  display.fillRoundRect(
    84, 20, 12, 17, 5,
    SSD1306_WHITE
  );

  // Neutral mouth

  display.drawLine(
    56, 44, 72, 44,
    SSD1306_WHITE
  );

  display.drawLine(
    56, 45, 72, 45,
    SSD1306_WHITE
  );
}

// ========================================
// 12. OLED uncomfortable face
// ========================================

void drawUncomfortableFace() {

  // Eyebrows

  display.drawLine(
    29, 19, 46, 24,
    SSD1306_WHITE
  );

  display.drawLine(
    82, 24, 99, 19,
    SSD1306_WHITE
  );

  // Eyes

  display.fillRoundRect(
    33, 28, 10, 10, 4,
    SSD1306_WHITE
  );

  display.fillRoundRect(
    85, 28, 10, 10, 4,
    SSD1306_WHITE
  );

  // Sad mouth

  display.drawLine(
    53, 48, 59, 42,
    SSD1306_WHITE
  );

  display.drawLine(
    59, 42, 69, 42,
    SSD1306_WHITE
  );

  display.drawLine(
    69, 42, 75, 48,
    SSD1306_WHITE
  );
}

// ========================================
// 13. OLED very dusty face
// ========================================

void drawDustyFace() {

  // Left closed eye

  display.drawLine(
    29, 21, 47, 37,
    SSD1306_WHITE
  );

  display.drawLine(
    29, 37, 47, 21,
    SSD1306_WHITE
  );

  // Right closed eye

  display.drawLine(
    81, 21, 99, 37,
    SSD1306_WHITE
  );

  display.drawLine(
    81, 37, 99, 21,
    SSD1306_WHITE
  );

  // Open mouth

  display.drawRoundRect(
    57, 40, 14, 10, 4,
    SSD1306_WHITE
  );
}

// ========================================
// 14. OLED main interface
// ========================================

void showDustFace(float level, int state) {

  if (!oledReady) {

    return;
  }

  // Clear display buffer only.
  // Previous image remains visible until
  // the new buffer is transferred.

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  // Top information

  display.setCursor(10, 1);

  display.print(F("Dust index: "));

  display.print(
    (int)(level + 0.5)
  );

  display.print(F("%"));

  // Divider

  display.drawFastHLine(
    0, 12, 128, SSD1306_WHITE
  );

  // Emotional feedback

  switch (state) {

    case 0:

      drawHappyFace();

      display.setCursor(25, 55);

      display.print(F("Happy & clean"));

      break;

    case 1:

      drawNeutralFace();

      display.setCursor(25, 55);

      display.print(F("Getting dusty"));

      break;

    case 2:

      drawUncomfortableFace();

      display.setCursor(25, 55);

      display.print(F("Feeling dusty"));

      break;

    default:

      drawDustyFace();

      display.setCursor(16, 55);

      display.print(F("Please clean me!"));

      break;
  }

  // Update OLED without switching it off

  display.display();
}

// ========================================
// 15. Error feedback
// ========================================

void showError() {

  pixels.clear();

  pixels.setPixelColor(
    0,
    pixels.Color(150, 0, 150)
  );

  pixels.show();

  if (oledReady) {

    display.clearDisplay();

    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);

    display.setCursor(28, 15);

    display.println(F("Sensor error"));

    display.setCursor(16, 32);

    display.println(F("Check light level"));

    display.display();
  }
}

// ========================================
// 16. Startup animation
// ========================================

void startupAnimation() {

  if (oledReady) {

    display.clearDisplay();

    display.setTextColor(SSD1306_WHITE);

    display.setTextSize(2);

    display.setCursor(4, 8);

    display.println(F("Dust Diary"));

    display.setTextSize(1);

    display.setCursor(22, 36);

    display.println(F("Prototype V3"));

    display.setCursor(19, 52);

    display.println(F("Starting up..."));

    display.display();
  }

  pixels.clear();

  for (int i = 0; i < NUM_PIXELS; i++) {

    pixels.setPixelColor(
      i,
      pixels.Color(0, 100, 255)
    );

    pixels.show();

    delay(120);
  }

  delay(1000);

  pixels.clear();
  pixels.show();
}

// ========================================
// 17. Serial Monitor results
// ========================================

void printResults() {

  Serial.println();

  Serial.println(
    F("--------------------------------")
  );

  Serial.print(F("Measurement #"));
  Serial.println(measurementNumber);

  // --------------------------------------
  // LDR measurements
  // --------------------------------------

  Serial.print(F("LDR    | OFF: "));
  Serial.print(ldrOff, 2);

  Serial.print(F(" | ON: "));
  Serial.print(ldrOn, 2);

  Serial.print(F(" | Signal: "));
  Serial.print(ldrSignal, 2);

  Serial.println(F(" ADC"));

  // --------------------------------------
  // BH1750 measurements
  // --------------------------------------

  if (bh1750Ready && !isnan(bhSignal)) {

    Serial.print(F("BH1750 | OFF: "));
    Serial.print(bhOff, 3);

    Serial.print(F(" | ON: "));
    Serial.print(bhOn, 3);

    Serial.print(F(" | Signal: "));
    Serial.print(bhSignal, 3);

    Serial.println(F(" lux"));

  } else {

    Serial.println(
      F("BH1750 | Invalid reading")
    );
  }

  // --------------------------------------
  // Dust index and emotional feedback
  // --------------------------------------

  if (ldrOff >= 1015 ||
      ldrOn >= 1015) {

    Serial.println(F("LDR SATURATED"));

  } else {

    Serial.print(F("Dust index: "));
    Serial.print(dustLevel, 1);
    Serial.print(F("%"));

    Serial.print(F(" | Mood: "));

    switch (mood) {

      case 0:

        Serial.println(F("HAPPY"));

        break;

      case 1:

        Serial.println(F("NEUTRAL"));

        break;

      case 2:

        Serial.println(F("UNCOMFORTABLE"));

        break;

      default:

        Serial.println(F("CLEAN ME"));

        break;
    }
  }

  Serial.println(
    F("--------------------------------")
  );
}

// ========================================
// 18. Setup
// ========================================

void setup() {

  Serial.begin(9600);

  // LDR and detection LED

  pinMode(LDR_PIN, INPUT);

  pinMode(LED_PIN, OUTPUT);

  digitalWrite(LED_PIN, LOW);

  // NeoPixel

  pixels.begin();

  pixels.setBrightness(
    PIXEL_BRIGHTNESS
  );

  pixels.clear();
  pixels.show();

  // I2C communication

  Wire.begin();

  // --------------------------------------
  // Initialise OLED
  // --------------------------------------

  oledReady = display.begin(
    SSD1306_SWITCHCAPVCC,
    OLED_ADDRESS
  );

  if (oledReady) {

    Serial.println(
      F("OLED initialised successfully.")
    );

  } else {

    Serial.println(
      F("OLED initialisation failed.")
    );
  }

  // --------------------------------------
  // Initialise BH1750
  // --------------------------------------

  bh1750Ready = lightMeter.begin(
    BH1750::CONTINUOUS_HIGH_RES_MODE_2
  );

  if (bh1750Ready) {

    Serial.println(
      F("BH1750 initialised successfully.")
    );

    Serial.println(
      F("BH1750 High Resolution Mode 2")
    );

  } else {

    Serial.println(
      F("BH1750 initialisation failed.")
    );

    Serial.println(
      F("Continuing with LDR only.")
    );
  }

  // Allow BH1750 to settle

  delay(500);

  startupAnimation();

  // --------------------------------------
  // Print system information
  // --------------------------------------

  Serial.println();

  Serial.println(
    F("============================")
  );

  Serial.println(
    F("       DUST DIARY V2")
  );

  Serial.println(
    F("============================")
  );

  Serial.println(
    F("Dual optical sensor comparison")
  );

  Serial.println(
    F("LDR + Light Sensor")
  );

  Serial.println(
    F("Continuous OLED display")
  );

  Serial.println(
    F("NeoPixel emotional feedback")
  );

  Serial.println(
    F("LDR controls display and LEDs")
  );

  Serial.println();

  Serial.print(F("Clean reference: "));
  Serial.println(CLEAN_SIGNAL);

  Serial.print(F("Dust reference: "));
  Serial.println(DUSTY_SIGNAL);

  Serial.println(
    F("============================")
  );
}

// ========================================
// 19. Main loop
// ========================================

void loop() {

  // Measure both optical sensors

  measureDust();

  // Check LDR saturation

  if (ldrOff >= 1015 ||
      ldrOn >= 1015) {

    showError();

    printResults();

    delay(DISPLAY_TIME);

    return;
  }

  // Preserve the V2 calculation method

  dustLevel = calculateDustLevel(
    ldrSignal
  );

  // Determine emotional state

  mood = getMood(dustLevel);

  // Update NeoPixel

  showDustLights(
    dustLevel,
    mood
  );

  // Update OLED
  // OLED remains on during the next measurement

  showDustFace(
    dustLevel,
    mood
  );

  // Print both sensor readings

  printResults();

  delay(DISPLAY_TIME);
}