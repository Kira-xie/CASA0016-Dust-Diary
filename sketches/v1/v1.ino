/*
 * Dust Diary - V1
 * CASA0016
 *
 * Optical dust sensing and NeoPixel feedback
 *
 * Hardware:
 * Arduino UNO
 * LDR          -> A0
 * White LED    -> D4
 * NeoPixel DIN -> D6
 * 8 NeoPixels
 * 100uF capacitor
 *
 * Serial commands:
 * c = Calibrate clean sample
 * h = Calibrate high dust reference
 * r = Reset calibration
 */

#include <Adafruit_NeoPixel.h>
#include <math.h>

// ========================================
// 1. Hardware configuration
// ========================================

const int LDR_PIN = A0;
const int LED_PIN = 4;
const int NEOPIXEL_PIN = 6;

const int NUM_PIXELS = 8;
const int BRIGHTNESS = 25;

Adafruit_NeoPixel pixels(
  NUM_PIXELS,
  NEOPIXEL_PIN,
  NEO_GRB + NEO_KHZ800
);

// ========================================
// 2. Measurement settings
// ========================================

const int SAMPLE_COUNT = 20;

const unsigned long SETTLE_TIME = 3000;
const unsigned long DISPLAY_TIME = 3000;

// Minimum difference between calibration samples
const float MIN_CALIBRATION_RANGE = 15.0;

// Ignore small changes near the clean baseline
const float NOISE_THRESHOLD = 3.0;

// ========================================
// 3. Calibration variables
// ========================================

float cleanSignal = 5.0;
float dustySignal = 70.0;

bool cleanCalibrated = true;
bool dustyCalibrated = true;

// ========================================
// 4. Average LDR readings
// ========================================

float readLight() {

  long total = 0;

  for (int i = 0; i < SAMPLE_COUNT; i++) {

    total += analogRead(LDR_PIN);

    delay(5);
  }

  return total / (float)SAMPLE_COUNT;
}

// ========================================
// 5. Optical measurement
// ========================================

float measureDust(
  float &offValue,
  float &onValue
) {

  // Prevent interference from NeoPixels
  pixels.clear();
  pixels.show();

  // Measure background light
  digitalWrite(LED_PIN, LOW);

  delay(SETTLE_TIME);

  offValue = readLight();

  // Measure reflected and scattered light
  digitalWrite(LED_PIN, HIGH);

  delay(SETTLE_TIME);

  onValue = readLight();

  // Turn off detection LED
  digitalWrite(LED_PIN, LOW);

  return onValue - offValue;
}

// ========================================
// 6. Calibration waiting indicator
// ========================================

void showWaiting() {

  pixels.clear();

  pixels.setPixelColor(
    0,
    pixels.Color(0, 0, 255)
  );

  pixels.show();
}

// ========================================
// 7. Error indicator
// ========================================

void showError() {

  pixels.clear();

  pixels.setPixelColor(
    0,
    pixels.Color(150, 0, 150)
  );

  pixels.show();
}

// ========================================
// 8. NeoPixel dust level feedback
// ========================================

void showDustLevel(float level) {

  level = constrain(level, 0.0, 100.0);

  // Calculate number of illuminated LEDs
  int litPixels = ceil(
    level * NUM_PIXELS / 100.0
  );

  litPixels = constrain(
    litPixels, 1, NUM_PIXELS
  );

  uint32_t colour;

  // Green
  if (level < 25.0) {

    colour = pixels.Color(0, 255, 0);

  }

  // Yellow
  else if (level < 50.0) {

    colour = pixels.Color(255, 180, 0);

  }

  // Orange
  else if (level < 75.0) {

    colour = pixels.Color(255, 70, 0);

  }

  // Red
  else {

    colour = pixels.Color(255, 0, 0);
  }

  pixels.clear();

  for (int i = 0; i < litPixels; i++) {

    pixels.setPixelColor(i, colour);
  }

  pixels.show();
}

// ========================================
// 9. Startup animation
// ========================================

void startupAnimation() {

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
// 10. Serial instructions
// ========================================

void printInstructions() {

  Serial.println();
  Serial.println("==========================");
  Serial.println("       DUST DIARY V1");
  Serial.println("==========================");

  Serial.println("Optical dust sensing");
  Serial.println("NeoPixel feedback");

  Serial.println();
  Serial.println("c = Clean calibration");
  Serial.println("h = High dust calibration");
  Serial.println("r = Reset calibration");

  Serial.println("==========================");
  Serial.println();
}

// ========================================
// 11. Setup
// ========================================

void setup() {

  Serial.begin(9600);

  pinMode(LDR_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);

  digitalWrite(LED_PIN, LOW);

  pixels.begin();

  // Limit power consumption
  pixels.setBrightness(BRIGHTNESS);

  pixels.clear();
  pixels.show();

  startupAnimation();

  printInstructions();

  showWaiting();
}

// ========================================
// 12. Main loop
// ========================================

void loop() {

  char command = '\0';

  // Read Serial Monitor commands
  while (Serial.available() > 0) {

    char incoming = Serial.read();

    if (incoming == 'c' ||
        incoming == 'h' ||
        incoming == 'r') {

      command = incoming;
    }
  }

  // Reset calibration
  if (command == 'r') {

    cleanSignal = 0.0;
    dustySignal = 0.0;

    cleanCalibrated = false;
    dustyCalibrated = false;

    Serial.println("Calibration reset.");
  }

  // ======================================
  // Measure optical signal
  // ======================================

  float offValue = 0.0;
  float onValue = 0.0;

  float signal = measureDust(
    offValue,
    onValue
  );

  Serial.print("OFF: ");
  Serial.print(offValue, 2);

  Serial.print(" | ON: ");
  Serial.print(onValue, 2);

  Serial.print(" | Signal: ");
  Serial.print(signal, 2);

  // ======================================
  // Sensor saturation check
  // ======================================

  if (offValue >= 1015 ||
      onValue >= 1015) {

    Serial.println(" | SENSOR SATURATED");

    showError();

    delay(DISPLAY_TIME);

    return;
  }

  // ======================================
  // Clean sample calibration
  // ======================================

  if (command == 'c') {

    cleanSignal = signal;

    cleanCalibrated = true;
    dustyCalibrated = false;

    Serial.println();
    Serial.print("Clean baseline saved: ");
    Serial.println(cleanSignal, 2);
  }

  // ======================================
  // High dust sample calibration
  // ======================================

  if (command == 'h') {

    if (!cleanCalibrated) {

      Serial.println();
      Serial.println("Calibrate clean sample first.");
    }

    else {

      float difference = fabs(
        signal - cleanSignal
      );

      if (difference >= MIN_CALIBRATION_RANGE) {

        dustySignal = signal;

        dustyCalibrated = true;

        Serial.println();
        Serial.print("Dust reference saved: ");
        Serial.println(dustySignal, 2);
      }

      else {

        Serial.println();
        Serial.println("Calibration difference too small.");

        Serial.print("Current difference: ");
        Serial.println(difference, 2);

        Serial.println("Increase sample contrast or adjust optics.");
      }
    }
  }

  // ======================================
  // Calculate dust index
  // ======================================

  if (cleanCalibrated &&
      dustyCalibrated) {

    float dustIndex =
      (signal - cleanSignal) /
      (dustySignal - cleanSignal)
      * 100.0;

    float displayLevel = dustIndex;

    // Small changes near clean baseline
    if (fabs(signal - cleanSignal)
        <= NOISE_THRESHOLD) {

      displayLevel = 0.0;
    }

    // Limit displayed index
    displayLevel = constrain(
      displayLevel,
      0.0,
      100.0
    );

    // Print calibration reference
    Serial.print(" | Clean: ");
    Serial.print(cleanSignal, 2);

    Serial.print(" | Reference: ");
    Serial.print(dustySignal, 2);

    // Print relative dust level
    Serial.print(" | Raw index: ");
    Serial.print(dustIndex, 1);

    Serial.print(" | Dust level: ");
    Serial.print(displayLevel, 1);
    Serial.print("%");

    Serial.print(" | Status: ");

    if (displayLevel == 0.0) {

      Serial.println("CLEAN");
    }

    else if (displayLevel < 25.0) {

      Serial.println("LOW");
    }

    else if (displayLevel < 50.0) {

      Serial.println("MODERATE");
    }

    else if (displayLevel < 75.0) {

      Serial.println("HIGH");
    }

    else {

      Serial.println("VERY DUSTY");
    }

    showDustLevel(displayLevel);
  }

  else {

    Serial.println(" | Waiting for calibration");

    showWaiting();
  }

  delay(DISPLAY_TIME);
}