/*
 * Light Sensor Test
 * CASA0016 - Connected Sensor Systems
 *
 * BH1750 High Sensitivity Optical Test
 *
 * Hardware:
 * Arduino UNO R3
 * BH1750          -> I2C (0x23)
 * White LED       -> D4
 * NeoPixel DIN    -> D6
 * OLED SDA        -> A4
 * OLED SCL        -> A5
 *
 * Features:
 * - BH1750 only
 * - High Resolution Mode 2
 * - MTreg = 254
 * - OFF / ON / OFF measurement
 * - Median filtering
 * - Ambient light compensation
 * - Automatic optical index
 * - Continuous OLED display
 * - Four facial expressions
 * - NeoPixel feedback
 * - No manual calibration
 * - No startup calibration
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

const int LED_PIN = 4;
const int NEOPIXEL_PIN = 6;

const int NUM_PIXELS = 8;
const int PIXEL_BRIGHTNESS = 25;

Adafruit_NeoPixel pixels(
  NUM_PIXELS,
  NEOPIXEL_PIN,
  NEO_GRB + NEO_KHZ800
);

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_ADDRESS 0x3C
#define BH1750_ADDRESS 0x23

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  -1
);

BH1750 lightMeter(BH1750_ADDRESS);

bool oledReady = false;
bool sensorReady = false;

// ========================================
// 2. Sensor configuration
// ========================================

// Maximum BH1750 measurement time setting

const uint8_t MTREG_VALUE = 254;

// Five independent samples per phase

const int SAMPLE_COUNT = 5;

const unsigned long SAMPLE_INTERVAL = 700;
const unsigned long SETTLE_TIME = 700;
const unsigned long DISPLAY_TIME = 3000;

// Conservative saturation limit

const float SATURATION_LIMIT = 7400.0;

// Ambient stability settings

const float MIN_AMBIENT_TOLERANCE = 0.5;
const float AMBIENT_TOLERANCE_RATIO = 0.05;

// ========================================
// 3. Optical response settings
// ========================================

// Fixed experimental signal range.
// These are NOT calibrated dust quantities.

const float SIGNAL_MIN = 1.0;
const float SIGNAL_MAX = 20.0;

// Ignore small variations near lower limit

const float NOISE_THRESHOLD = 0.3;

// Hysteresis in optical index points

const float HYSTERESIS = 3.0;

// ========================================
// 4. Measurement variables
// ========================================

float lightOff1 = NAN;
float lightOn = NAN;
float lightOff2 = NAN;

float ambientAverage = NAN;
float ambientDrift = NAN;

float lightSignal = NAN;

float opticalIndex = NAN;

int mood = -1;

bool measurementValid = false;

unsigned long measurementNumber = 0;

// ========================================
// 5. Validate BH1750 readings
// ========================================

bool validLux(float lux) {

  if (isnan(lux) || isinf(lux)) {
    return false;
  }

  if (lux < 0.0) {
    return false;
  }

  if (lux >= SATURATION_LIMIT) {
    return false;
  }

  return true;
}

// ========================================
// 6. Sort samples
// ========================================

void sortSamples(float values[], int count) {

  for (int i = 1; i < count; i++) {

    float key = values[i];

    int j = i - 1;

    while (j >= 0 && values[j] > key) {

      values[j + 1] = values[j];

      j--;
    }

    values[j + 1] = key;
  }
}

// ========================================
// 7. Median light measurement
// ========================================

float readMedianLight() {

  if (!sensorReady) {
    return NAN;
  }

  float samples[SAMPLE_COUNT];

  for (int i = 0; i < SAMPLE_COUNT; i++) {

    delay(SAMPLE_INTERVAL);

    float lux = lightMeter.readLightLevel();

    if (!validLux(lux)) {

      Serial.print(F("Invalid reading: "));
      Serial.println(lux, 3);

      return NAN;
    }

    samples[i] = lux;
  }

  sortSamples(samples, SAMPLE_COUNT);

  return samples[SAMPLE_COUNT / 2];
}

// ========================================
// 8. Measure one optical phase
// ========================================

float measurePhase(bool ledState) {

  digitalWrite(
    LED_PIN,
    ledState ? HIGH : LOW
  );

  delay(SETTLE_TIME);

  return readMedianLight();
}

// ========================================
// 9. OFF / ON / OFF optical measurement
// ========================================

bool measureLight() {

  measurementNumber++;

  // Turn off NeoPixels during optical sensing

  pixels.clear();
  pixels.show();

  // OLED remains continuously visible

  // --------------------------------------
  // Phase 1: Background light
  // --------------------------------------

  lightOff1 = measurePhase(false);

  // --------------------------------------
  // Phase 2: Active illumination
  // --------------------------------------

  lightOn = measurePhase(true);

  // --------------------------------------
  // Phase 3: Background light again
  // --------------------------------------

  lightOff2 = measurePhase(false);

  // Keep detection LED off after measurement

  digitalWrite(LED_PIN, LOW);

  // Validate readings

  if (!validLux(lightOff1) ||
      !validLux(lightOn) ||
      !validLux(lightOff2)) {

    lightSignal = NAN;
    ambientAverage = NAN;
    ambientDrift = NAN;

    Serial.println(
      F("Rejected: invalid sensor reading")
    );

    return false;
  }

  // Calculate background illumination

  ambientAverage =
    (lightOff1 + lightOff2) / 2.0;

  // Calculate background variation

  ambientDrift =
    fabs(lightOff2 - lightOff1);

  // Compensated optical signal

  lightSignal =
    lightOn - ambientAverage;

  // Calculate allowed ambient variation

  float ambientTolerance = max(
    MIN_AMBIENT_TOLERANCE,
    ambientAverage * AMBIENT_TOLERANCE_RATIO
  );

  // Reject unstable measurements

  if (ambientDrift > ambientTolerance) {

    Serial.println(
      F("Rejected: unstable ambient light")
    );

    return false;
  }

  // Reject suspicious negative signals

  if (lightSignal < -ambientTolerance) {

    Serial.println(
      F("Rejected: negative optical signal")
    );

    return false;
  }

  return true;
}

// ========================================
// 10. Calculate optical index
// ========================================

float calculateOpticalIndex(float signal) {

  if (isnan(signal)) {
    return NAN;
  }

  // Ignore small variations near lower limit

  if (signal <=
      SIGNAL_MIN + NOISE_THRESHOLD) {

    return 0.0;
  }

  // Map measured optical signal to 0-100

  float index =
    (signal - SIGNAL_MIN) /
    (SIGNAL_MAX - SIGNAL_MIN)
    * 100.0;

  return constrain(
    index,
    0.0,
    100.0
  );
}

// ========================================
// 11. Emotional state with hysteresis
// ========================================

int getMood(float index, int previousMood) {

  // First valid measurement

  if (previousMood < 0 ||
      previousMood > 3) {

    if (index < 25.0) {
      return 0;
    }

    if (index < 50.0) {
      return 1;
    }

    if (index < 75.0) {
      return 2;
    }

    return 3;
  }

  const float boundaries[3] = {
    25.0,
    50.0,
    75.0
  };

  int state = previousMood;

  // Increasing optical response

  while (
    state < 3 &&
    index >= boundaries[state] + HYSTERESIS
  ) {

    state++;
  }

  // Decreasing optical response

  while (
    state > 0 &&
    index < boundaries[state - 1] - HYSTERESIS
  ) {

    state--;
  }

  return state;
}

// ========================================
// 12. NeoPixel feedback
// ========================================

void showLights(float index, int state) {

  int litPixels = ceil(
    index * NUM_PIXELS / 100.0
  );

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
// 13. OLED happy face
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
// 14. OLED neutral face
// ========================================

void drawNeutralFace() {

  display.fillRoundRect(
    32, 20, 12, 17, 5,
    SSD1306_WHITE
  );

  display.fillRoundRect(
    84, 20, 12, 17, 5,
    SSD1306_WHITE
  );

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
// 15. OLED uncomfortable face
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
// 16. OLED very dusty face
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
// 17. OLED main interface
// ========================================

void showFace(float index, int state) {

  if (!oledReady) {
    return;
  }

  // Only clear internal framebuffer.
  // OLED remains visible during sensing.

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  // Display optical test index

  display.setCursor(7, 1);

  display.print(F("Light index: "));

  display.print(
    (int)(index + 0.5)
  );

  display.print(F("/100"));

  display.drawFastHLine(
    0, 12, 128,
    SSD1306_WHITE
  );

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

  display.display();
}

// ========================================
// 18. Waiting screen
// ========================================

void showWaiting() {

  pixels.clear();

  pixels.setPixelColor(
    0,
    pixels.Color(0, 100, 255)
  );

  pixels.show();

  if (!oledReady) {
    return;
  }

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(13, 8);
  display.println(F("Light Sensor Test"));

  display.setCursor(25, 27);
  display.println(F("Measuring..."));

  display.setCursor(10, 48);
  display.println(F("Keep sample still"));

  display.display();
}

// ========================================
// 19. Error feedback
// ========================================

void showError() {

  pixels.clear();

  pixels.setPixelColor(
    0,
    pixels.Color(150, 0, 150)
  );

  pixels.show();

  if (!oledReady) {
    return;
  }

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(25, 12);
  display.println(F("Sensor error"));

  display.setCursor(10, 30);
  display.println(F("Check BH1750"));

  display.setCursor(10, 45);
  display.println(F("Check connections"));

  display.display();
}

// ========================================
// 20. Restore previous valid result
// ========================================

void restorePreviousResult() {

  if (!isnan(opticalIndex) &&
      mood >= 0) {

    // Restore previous NeoPixel state

    showLights(opticalIndex, mood);

    // Keep previous OLED expression visible

    return;
  }

  showWaiting();
}

// ========================================
// 21. Startup animation
// ========================================

void startupAnimation() {

  if (oledReady) {

    display.clearDisplay();

    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(2);

    display.setCursor(34, 4);
    display.println(F("Light"));

    display.setCursor(28, 22);
    display.println(F("Sensor"));

    display.setCursor(40, 40);
    display.println(F("Test"));

    display.display();
  }

  pixels.clear();

  for (int i = 0; i < NUM_PIXELS; i++) {

    pixels.setPixelColor(
      i,
      pixels.Color(0, 100, 255)
    );

    pixels.show();

    delay(100);
  }

  delay(500);

  pixels.clear();
  pixels.show();
}

// ========================================
// 22. Serial Monitor output
// ========================================

void printResults() {

  Serial.println();

  Serial.println(
    F("--------------------------------")
  );

  Serial.print(F("Measurement #"));
  Serial.println(measurementNumber);

  Serial.print(F("OFF 1: "));
  Serial.print(lightOff1, 3);
  Serial.println(F(" lux"));

  Serial.print(F("ON:    "));
  Serial.print(lightOn, 3);
  Serial.println(F(" lux"));

  Serial.print(F("OFF 2: "));
  Serial.print(lightOff2, 3);
  Serial.println(F(" lux"));

  Serial.print(F("Ambient average: "));
  Serial.println(ambientAverage, 3);

  Serial.print(F("Ambient drift:   "));
  Serial.println(ambientDrift, 3);

  Serial.print(F("Signal:          "));
  Serial.print(lightSignal, 3);
  Serial.println(F(" lux"));

  Serial.print(F("Quality: "));

  if (!measurementValid) {

    Serial.println(F("REJECTED"));

    Serial.println(
      F("Previous valid result retained")
    );

    Serial.println(
      F("--------------------------------")
    );

    return;
  }

  Serial.println(F("ACCEPTED"));

  Serial.print(F("Optical index: "));

  Serial.print(opticalIndex, 1);

  Serial.println(F(" / 100"));

  Serial.print(F("Mood: "));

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

  Serial.println(
    F("--------------------------------")
  );
}

// ========================================
// 23. Initialise BH1750
// ========================================

bool initialiseSensor() {

  bool connected = lightMeter.begin(
    BH1750::CONTINUOUS_HIGH_RES_MODE_2
  );

  if (!connected) {
    return false;
  }

  if (!lightMeter.setMTreg(MTREG_VALUE)) {
    return false;
  }

  delay(700);

  return true;
}

// ========================================
// 24. Setup
// ========================================

void setup() {

  Serial.begin(9600);

  pinMode(LED_PIN, OUTPUT);

  digitalWrite(LED_PIN, LOW);

  // Initialise NeoPixels

  pixels.begin();

  pixels.setBrightness(
    PIXEL_BRIGHTNESS
  );

  pixels.clear();
  pixels.show();

  // Initialise I2C

  Wire.begin();

  // Initialise OLED

  oledReady = display.begin(
    SSD1306_SWITCHCAPVCC,
    OLED_ADDRESS
  );

  if (oledReady) {

    Serial.println(
      F("OLED connected successfully.")
    );

  } else {

    Serial.println(
      F("OLED connection failed.")
    );
  }

  // Initialise BH1750

  sensorReady = initialiseSensor();

  if (sensorReady) {

    Serial.println(
      F("BH1750 connected successfully.")
    );

  } else {

    Serial.println(
      F("BH1750 connection failed.")
    );
  }

  startupAnimation();

  Serial.println();

  Serial.println(
    F("============================")
  );

  Serial.println(
    F("      LIGHT SENSOR TEST")
  );

  Serial.println(
    F("============================")
  );

  Serial.println(
    F("BH1750 High Resolution Mode 2")
  );

  Serial.print(F("MTreg: "));
  Serial.println(MTREG_VALUE);

  Serial.print(F("Signal minimum: "));
  Serial.println(SIGNAL_MIN);

  Serial.print(F("Signal maximum: "));
  Serial.println(SIGNAL_MAX);

  Serial.println(
    F("No calibration required")
  );

  Serial.println(
    F("Automatic optical measurement")
  );

  Serial.println(
    F("============================")
  );

  if (sensorReady) {

    showWaiting();

  } else {

    showError();
  }
}

// ========================================
// 25. Main loop
// ========================================

void loop() {

  // Retry connection if sensor is unavailable

  if (!sensorReady) {

    showError();

    Serial.println(
      F("Retrying BH1750 connection...")
    );

    delay(3000);

    sensorReady = initialiseSensor();

    if (sensorReady) {

      Serial.println(
        F("BH1750 reconnected.")
      );

      showWaiting();
    }

    return;
  }

  // Perform optical measurement

  measurementValid = measureLight();

  // Reject unstable measurements

  if (!measurementValid) {

    restorePreviousResult();

    printResults();

    delay(DISPLAY_TIME);

    return;
  }

  // Automatically calculate optical index

  float newIndex =
    calculateOpticalIndex(lightSignal);

  if (isnan(newIndex)) {

    restorePreviousResult();

    delay(DISPLAY_TIME);

    return;
  }

  opticalIndex = newIndex;

  // Determine emotional state

  mood = getMood(
    opticalIndex,
    mood
  );

  // Update NeoPixel feedback

  showLights(
    opticalIndex,
    mood
  );

  // Update OLED without switching it off

  showFace(
    opticalIndex,
    mood
  );

  // Print results

  printResults();

  delay(DISPLAY_TIME);
}