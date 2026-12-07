/*
 * Dust Diary V3 - Light Sensor Stability
 * Dust Diary - CASA0016
 *
 * Arduino UNO R3
 * BH1750 SDA     -> A4 / SDA
 * BH1750 SCL     -> A5 / SCL
 * White LED      -> D4
 * NeoPixel DIN   -> D6
 * OLED SDA       -> A4
 * OLED SCL       -> A5
 *
 * No manual calibration
 * No startup calibration
 *
 * Features:
 * - High sensitivity BH1750
 * - One-time measurement
 * - Alternating optical sampling
 * - Ambient light compensation
 * - Outlier rejection
 * - Median filtering
 * - EMA smoothing
 * - Display deadband
 * - Mood hysteresis
 * - Continuous OLED display
 */

#include <Wire.h>
#include <BH1750.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_NeoPixel.h>
#include <math.h>

// ========================================
// 1. Hardware
// ========================================

const int LED_PIN = 4;
const int NEOPIXEL_PIN = 6;

const int NUM_PIXELS = 8;
const int PIXEL_BRIGHTNESS = 25;

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_ADDRESS 0x3C
#define BH1750_ADDRESS 0x23

Adafruit_NeoPixel pixels(
  NUM_PIXELS,
  NEOPIXEL_PIN,
  NEO_GRB + NEO_KHZ800
);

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
// 2. Measurement settings
// ========================================

const uint8_t MTREG_VALUE = 254;

const unsigned long INTEGRATION_TIME = 750;
const unsigned long LED_SETTLE_TIME = 50;
const unsigned long DISPLAY_TIME = 2000;

const int SAMPLE_COUNT = 5;
const int MIN_VALID_SAMPLES = 3;

const float SATURATION_LIMIT = 7400.0;

// Experimental quality thresholds

const float MAX_AMBIENT_DRIFT = 0.5;
const float MAX_SIGNAL_DEVIATION = 0.6;

const float AMBIENT_WARNING = 5.0;

// ========================================
// 3. Experimental index settings
// ========================================

// Temporary optical response range.
// Replace with measured references
// after controlled dust experiments.

const float CLEAN_REFERENCE = 1.0;
const float HIGH_REFERENCE = 20.0;

// EMA smoothing coefficient

const float EMA_ALPHA = 0.25;

// Prevent small display fluctuations

const float INDEX_DEADBAND = 2.0;

// Prevent rapid mood changes

const float MOOD_HYSTERESIS = 3.0;

// ========================================
// 4. Measurement variables
// ========================================

float rawSignal = NAN;
float filteredSignal = NAN;

float opticalIndex = NAN;
float displayedIndex = NAN;

float ambientAverage = NAN;
float ambientDrift = NAN;
float signalSpread = NAN;

int validSampleCount = 0;
int inlierCount = 0;
int mood = -1;

unsigned long measurementNumber = 0;

bool measurementValid = false;

// ========================================
// 5. Validate readings
// ========================================

bool validLux(float value) {

  return !isnan(value) &&
         !isinf(value) &&
         value >= 0.0 &&
         value < SATURATION_LIMIT;
}

// ========================================
// 6. Single fresh BH1750 measurement
// ========================================

float readFreshLux(bool ledState) {

  digitalWrite(
    LED_PIN,
    ledState ? HIGH : LOW
  );

  delay(LED_SETTLE_TIME);

  // Start a new integration after LED changes

  if (!lightMeter.configure(
        BH1750::ONE_TIME_HIGH_RES_MODE_2)) {

    return NAN;
  }

  delay(INTEGRATION_TIME);

  float value = lightMeter.readLightLevel();

  if (!validLux(value)) {

    return NAN;
  }

  return value;
}

// ========================================
// 7. Median filter
// ========================================

float getMedian(float values[], int count) {

  if (count <= 0) {
    return NAN;
  }

  float sorted[SAMPLE_COUNT];

  for (int i = 0; i < count; i++) {

    sorted[i] = values[i];
  }

  for (int i = 1; i < count; i++) {

    float key = sorted[i];

    int j = i - 1;

    while (j >= 0 && sorted[j] > key) {

      sorted[j + 1] = sorted[j];

      j--;
    }

    sorted[j + 1] = key;
  }

  if (count % 2 == 0) {

    return (
      sorted[count / 2 - 1] +
      sorted[count / 2]
    ) / 2.0;
  }

  return sorted[count / 2];
}

// ========================================
// 8. Alternating optical measurement
// ========================================

bool measureLight() {

  measurementNumber++;

  rawSignal = NAN;
  ambientAverage = NAN;
  ambientDrift = NAN;
  signalSpread = NAN;

  validSampleCount = 0;
  inlierCount = 0;

  // Disable NeoPixel during sensing

  pixels.clear();
  pixels.show();

  // OLED remains visible

  float signals[SAMPLE_COUNT];

  float ambientTotal = 0.0;
  float maximumDrift = 0.0;

  int ambientCount = 0;

  Serial.println();
  Serial.println(F("--------------------------"));

  Serial.print(F("Measurement #"));
  Serial.println(measurementNumber);

  // First background reading

  float offBefore = readFreshLux(false);

  for (int i = 0; i < SAMPLE_COUNT; i++) {

    float onValue = readFreshLux(true);

    float offAfter = readFreshLux(false);

    if (validLux(offBefore) &&
        validLux(onValue) &&
        validLux(offAfter)) {

      float background =
        (offBefore + offAfter) / 2.0;

      float drift =
        fabs(offAfter - offBefore);

      float signal =
        onValue - background;

      ambientTotal += background;
      ambientCount++;

      if (drift > maximumDrift) {

        maximumDrift = drift;
      }

      Serial.print(F("Sample "));
      Serial.print(i + 1);

      Serial.print(F(" | OFF1: "));
      Serial.print(offBefore, 3);

      Serial.print(F(" | ON: "));
      Serial.print(onValue, 3);

      Serial.print(F(" | OFF2: "));
      Serial.print(offAfter, 3);

      Serial.print(F(" | Signal: "));
      Serial.print(signal, 3);

      Serial.print(F(" | Drift: "));
      Serial.print(drift, 3);

      // Reject unstable background
      // and strongly negative signals

      if (drift <= MAX_AMBIENT_DRIFT &&
          signal >= -MAX_AMBIENT_DRIFT) {

        signals[validSampleCount] = signal;

        validSampleCount++;

        Serial.println(F(" | OK"));

      } else {

        Serial.println(F(" | REJECTED"));
      }

    } else {

      Serial.println(F("Invalid sensor reading"));
    }

    // Reuse latest OFF as the next background

    offBefore = offAfter;
  }

  digitalWrite(LED_PIN, LOW);

  if (ambientCount > 0) {

    ambientAverage =
      ambientTotal / ambientCount;

    ambientDrift = maximumDrift;
  }

  if (validSampleCount < MIN_VALID_SAMPLES) {

    Serial.println(
      F("Rejected: insufficient stable samples")
    );

    return false;
  }

  // Calculate median of valid signals

  float medianSignal =
    getMedian(signals, validSampleCount);

  float minimumSignal = signals[0];
  float maximumSignal = signals[0];

  float acceptedSignals[SAMPLE_COUNT];

  for (int i = 0; i < validSampleCount; i++) {

    minimumSignal =
      min(minimumSignal, signals[i]);

    maximumSignal =
      max(maximumSignal, signals[i]);

    // Reject values far from the median

    if (fabs(signals[i] - medianSignal)
        <= MAX_SIGNAL_DEVIATION) {

      acceptedSignals[inlierCount] = signals[i];

      inlierCount++;
    }
  }

  signalSpread = maximumSignal - minimumSignal;

  if (inlierCount < MIN_VALID_SAMPLES) {

    Serial.println(
      F("Rejected: inconsistent optical signals")
    );

    return false;
  }

  rawSignal = getMedian(
    acceptedSignals,
    inlierCount
  );

  return true;
}

// ========================================
// 9. EMA smoothing
// ========================================

float smoothSignal(float newSignal) {

  if (isnan(filteredSignal)) {

    filteredSignal = newSignal;

  } else {

    filteredSignal =
      EMA_ALPHA * newSignal +
      (1.0 - EMA_ALPHA) * filteredSignal;
  }

  return filteredSignal;
}

// ========================================
// 10. Calculate relative optical index
// ========================================

float calculateOpticalIndex(float signal) {

  float range =
    HIGH_REFERENCE - CLEAN_REFERENCE;

  if (fabs(range) < 0.001) {

    return NAN;
  }

  float index =
    (signal - CLEAN_REFERENCE) /
    range * 100.0;

  return constrain(index, 0.0, 100.0);
}

// ========================================
// 11. Display stability
// ========================================

float updateDisplayedIndex(float newIndex) {

  if (isnan(displayedIndex)) {

    displayedIndex = newIndex;

  } else if (
    fabs(newIndex - displayedIndex)
      >= INDEX_DEADBAND ||
    newIndex == 0.0 ||
    newIndex == 100.0
  ) {

    displayedIndex = newIndex;
  }

  return displayedIndex;
}

// ========================================
// 12. Emotional state with hysteresis
// ========================================

int getMood(float index, int previousMood) {

  const float boundaries[3] = {
    25.0, 50.0, 75.0
  };

  if (previousMood < 0 ||
      previousMood > 3) {

    if (index < 25.0) return 0;
    if (index < 50.0) return 1;
    if (index < 75.0) return 2;

    return 3;
  }

  int state = previousMood;

  while (
    state < 3 &&
    index >= boundaries[state] + MOOD_HYSTERESIS
  ) {

    state++;
  }

  while (
    state > 0 &&
    index < boundaries[state - 1] - MOOD_HYSTERESIS
  ) {

    state--;
  }

  return state;
}

// ========================================
// 13. NeoPixel feedback
// ========================================

void showLights(float index, int state) {

  int litPixels = ceil(
    index * NUM_PIXELS / 100.0
  );

  litPixels = constrain(
    litPixels, 1, NUM_PIXELS
  );

  uint32_t colour;

  switch (state) {

    case 0:
      colour = pixels.Color(0, 255, 0);
      break;

    case 1:
      colour = pixels.Color(255, 180, 0);
      break;

    case 2:
      colour = pixels.Color(255, 70, 0);
      break;

    default:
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
// 14. OLED happy face
// ========================================

void drawHappyFace() {

  display.drawLine(29, 31, 35, 23, WHITE);
  display.drawLine(35, 23, 41, 23, WHITE);
  display.drawLine(41, 23, 47, 31, WHITE);

  display.drawLine(81, 31, 87, 23, WHITE);
  display.drawLine(87, 23, 93, 23, WHITE);
  display.drawLine(93, 23, 99, 31, WHITE);

  display.drawLine(53, 39, 59, 45, WHITE);
  display.drawLine(59, 45, 69, 45, WHITE);
  display.drawLine(69, 45, 75, 39, WHITE);
}

// ========================================
// 15. OLED neutral face
// ========================================

void drawNeutralFace() {

  display.fillRoundRect(32, 20, 12, 17, 5, WHITE);
  display.fillRoundRect(84, 20, 12, 17, 5, WHITE);

  display.drawLine(56, 44, 72, 44, WHITE);
  display.drawLine(56, 45, 72, 45, WHITE);
}

// ========================================
// 16. OLED uncomfortable face
// ========================================

void drawUncomfortableFace() {

  display.drawLine(29, 19, 46, 24, WHITE);
  display.drawLine(82, 24, 99, 19, WHITE);

  display.fillRoundRect(33, 28, 10, 10, 4, WHITE);
  display.fillRoundRect(85, 28, 10, 10, 4, WHITE);

  display.drawLine(53, 48, 59, 42, WHITE);
  display.drawLine(59, 42, 69, 42, WHITE);
  display.drawLine(69, 42, 75, 48, WHITE);
}

// ========================================
// 17. OLED very dusty face
// ========================================

void drawDustyFace() {

  display.drawLine(29, 21, 47, 37, WHITE);
  display.drawLine(29, 37, 47, 21, WHITE);

  display.drawLine(81, 21, 99, 37, WHITE);
  display.drawLine(81, 37, 99, 21, WHITE);

  display.drawRoundRect(57, 40, 14, 10, 4, WHITE);
}

// ========================================
// 18. OLED interface
// ========================================

void showFace(float index, int state, bool hold) {

  if (!oledReady) {

    return;
  }

  // Clear framebuffer only.
  // Physical screen remains visible.

  display.clearDisplay();

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(4, 1);

  if (hold) {

    display.print(F("HOLD: "));

  } else {

    display.print(F("Light index: "));
  }

  display.print((int)(index + 0.5));
  display.print(F("/100"));

  display.drawFastHLine(
    0, 12, 128, SSD1306_WHITE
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
// 19. Waiting / unstable measurement
// ========================================

void showWaiting() {

  pixels.clear();

  pixels.setPixelColor(
    0, pixels.Color(0, 100, 255)
  );

  pixels.show();

  if (!oledReady) return;

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(13, 5);
  display.println(F("Dust Diary V4"));

  display.setCursor(10, 27);
  display.println(F("Waiting for stable"));

  display.setCursor(28, 40);
  display.println(F("measurement"));

  display.setCursor(13, 55);
  display.println(F("Check ambient light"));

  display.display();
}

// ========================================
// 20. Sensor error
// ========================================

void showError() {

  pixels.clear();

  pixels.setPixelColor(
    0, pixels.Color(150, 0, 150)
  );

  pixels.show();

  if (!oledReady) return;

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(25, 15);
  display.println(F("Sensor error"));

  display.setCursor(25, 35);
  display.println(F("Check BH1750"));

  display.display();
}

// ========================================
// 21. Hold previous valid result
// ========================================

void restorePreviousResult() {

  if (!isnan(displayedIndex) && mood >= 0) {

    showLights(displayedIndex, mood);

    showFace(
      displayedIndex,
      mood,
      true
    );

  } else {

    showWaiting();
  }
}

// ========================================
// 22. Serial Monitor output
// ========================================

void printResults() {

  Serial.println();

  Serial.print(F("Ambient average: "));
  Serial.print(ambientAverage, 3);
  Serial.println(F(" lux"));

  Serial.print(F("Maximum ambient drift: "));
  Serial.print(ambientDrift, 3);
  Serial.println(F(" lux"));

  Serial.print(F("Valid samples: "));
  Serial.print(validSampleCount);
  Serial.print(F("/"));
  Serial.println(SAMPLE_COUNT);

  Serial.print(F("Consistent samples: "));
  Serial.println(inlierCount);

  Serial.print(F("Signal spread: "));
  Serial.print(signalSpread, 3);
  Serial.println(F(" lux"));

  Serial.print(F("Raw median signal: "));
  Serial.print(rawSignal, 3);
  Serial.println(F(" lux"));

  Serial.print(F("Filtered signal: "));
  Serial.print(filteredSignal, 3);
  Serial.println(F(" lux"));

  if (measurementValid) {

    Serial.println(F("Quality: ACCEPTED"));

  } else {

    Serial.println(F("Quality: REJECTED"));
    Serial.println(F("Previous result held"));
  }

  Serial.print(F("Displayed optical index: "));
  Serial.print(displayedIndex, 1);
  Serial.println(F(" / 100"));

  if (!isnan(ambientAverage) &&
      ambientAverage > AMBIENT_WARNING) {

    Serial.println(
      F("WARNING: High ambient light")
    );
  }

  Serial.println(F("--------------------------"));
}

// ========================================
// 23. Initialise BH1750
// ========================================

bool initialiseSensor() {

  if (!lightMeter.begin(
        BH1750::ONE_TIME_HIGH_RES_MODE_2,
        BH1750_ADDRESS,
        &Wire)) {

    return false;
  }

  if (!lightMeter.setMTreg(MTREG_VALUE)) {

    return false;
  }

  delay(INTEGRATION_TIME);

  return true;
}

// ========================================
// 24. Setup
// ========================================

void setup() {

  Serial.begin(9600);

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  pixels.begin();
  pixels.setBrightness(PIXEL_BRIGHTNESS);

  pixels.clear();
  pixels.show();

  Wire.begin();

  oledReady = display.begin(
    SSD1306_SWITCHCAPVCC,
    OLED_ADDRESS
  );

  sensorReady = initialiseSensor();

  Serial.println();

  Serial.println(
    F("DUST DIARY V3")
  );

  Serial.println(
    F("Light Sensor High Resolution Mode 2")
  );

  Serial.print(F("MTreg: "));
  Serial.println(MTREG_VALUE);

  Serial.println(
    F("Automatic alternating sampling")
  );

  Serial.println(
    F("Median + EMA filtering")
  );

  Serial.println(
    F("No calibration required")
  );

  if (sensorReady) {

    Serial.println(F("Light Sensor connected"));
    showWaiting();

  } else {

    Serial.println(F("Light Sensor failed"));
    showError();
  }
}

// ========================================
// 25. Main loop
// ========================================

void loop() {

  if (!sensorReady) {

    showError();

    delay(2000);

    sensorReady = initialiseSensor();

    return;
  }

  measurementValid = measureLight();

  if (!measurementValid) {

    restorePreviousResult();

    printResults();

    delay(DISPLAY_TIME);

    return;
  }

  // Smooth valid optical measurements only

  smoothSignal(rawSignal);

  opticalIndex =
    calculateOpticalIndex(filteredSignal);

  if (isnan(opticalIndex)) {

    measurementValid = false;

    restorePreviousResult();

    printResults();

    delay(DISPLAY_TIME);

    return;
  }

  updateDisplayedIndex(opticalIndex);

  mood = getMood(displayedIndex, mood);

  showLights(displayedIndex, mood);

  showFace(displayedIndex, mood, false);

  printResults();

  delay(DISPLAY_TIME);
}