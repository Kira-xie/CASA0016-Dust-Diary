/* Dust Diary V5 - Dual LED and Sound
 * Arduino UNO | BH1750 0x23 | SSD1306 0x3C
 * White LEDs D4/D5 | 8 NeoPixels D6 | Piezo D7 | I2C A4/A5
 * Mapping direction is selectable; references are provisional.
 * No runtime calibration. References are provisional.
 */
#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_NeoPixel.h>

// 1. Hardware and experimental settings
constexpr uint8_t WHITE_LED_PIN = 4;
constexpr uint8_t WHITE_LED_PIN_2 = 5;
constexpr uint8_t BUZZER_PIN = 7;
constexpr bool ENABLE_SECOND_LED = true; // false: single-LED comparison
constexpr bool ENABLE_SOUND = true; // false: mute all sound
constexpr uint8_t NEOPIXEL_PIN = 6;
constexpr uint8_t NUM_PIXELS = 8;
constexpr uint8_t BH1750_ADDRESS = 0x23;
constexpr uint8_t OLED_ADDRESS = 0x3C;
constexpr uint8_t MTREG = 254;
// Provisional reference endpoints. Set false for inverse mapping.
constexpr bool HIGHER_SIGNAL_MORE_DUST = false; // true
constexpr float LOW_REFERENCE = 33.400f; // provisional dual-LED dusty reference
constexpr float HIGH_REFERENCE = 44.400f; // provisional dual-LED clean reference
constexpr float CLEAN_REFERENCE = HIGHER_SIGNAL_MORE_DUST ? LOW_REFERENCE : HIGH_REFERENCE;
constexpr float DUST_REFERENCE = HIGHER_SIGNAL_MORE_DUST ? HIGH_REFERENCE : LOW_REFERENCE;
constexpr uint8_t SAMPLE_COUNT = 3;
constexpr uint8_t MAX_ATTEMPTS = 8;
constexpr float MAX_AMBIENT_DRIFT = 0.35f;
constexpr unsigned long SAMPLE_INTERVAL = 50;
constexpr unsigned long CYCLE_INTERVAL = 200;
constexpr bool BLANK_PIXELS_WHILE_SENSING = false;

// Three valid rounds, each with three flashes. Lock the highest index.
constexpr uint8_t ROUND_COUNT = 3;
constexpr float MAX_TRIMMED_SPREAD = 0.23f;
constexpr float CHANGE_PAIR_SPREAD = 0.12f;
constexpr float STEP_AGREEMENT = 0.08f;
// An ambient-drift hint starts a fresh three-round capture.
// Optical-only changes still require all three rounds.
constexpr bool ENABLE_OPTICAL_RETRIGGER = false; // only ambient drift starts automatic recapture
constexpr float OPTICAL_CHANGE_THRESHOLD = 0.12f;
// Escape a zero lock only after three consecutive positive signals.
constexpr float ZERO_EXIT_MARGIN = 0.04f; // lux beyond the clean reference
constexpr float MOOD_HYSTERESIS = 3.0f;

// Optional empty-holder detection. Enable ONLY after measuring the empty
// holder and checking that its interval is distinct from ALL dish signals.
constexpr bool ENABLE_EMPTY_DETECTION = false;
constexpr float EMPTY_REFERENCE = 0.0f; // placeholder, NOT measured
constexpr float EMPTY_TOLERANCE = 0.10f; // experimental starting point
constexpr uint8_t EMPTY_CONFIRM_SAMPLES = 2;
static_assert(MTREG >= 31 && MTREG <= 254, "Invalid MTreg");
static_assert(HIGH_REFERENCE > LOW_REFERENCE, "Invalid references");
static_assert(SAMPLE_COUNT == 3, "Median requires three samples");

Adafruit_NeoPixel pixels(NUM_PIXELS, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);
Adafruit_SSD1306 display(128, 64, &Wire, -1);
bool oledReady = false;
float displayedIndex = NAN;
float lockedReferenceSignal = NAN; // median of the three locked rounds, not their maximum
float rounds[ROUND_COUNT];
uint8_t roundCount = 0;
uint8_t emptyStreak = 0;
int currentMood = -1;
unsigned long cycleNumber = 0;
enum CaptureState : uint8_t { INITIAL_CAPTURE, LOCKED, AMBIENT_CAPTURE, OPTICAL_CAPTURE, REMOVAL_CAPTURE };
CaptureState captureState = INITIAL_CAPTURE;

// 2. Raw BH1750 acquisition
enum Quality : uint8_t { OK, BUS_ERROR, SATURATED, AMBIENT_DRIFT, NEGATIVE_SIGNAL };
struct RawReading { uint16_t raw; unsigned long time; Quality quality; };
struct Sample { float signal, ambient, drift; Quality quality; };
// Reuse OFF2 as the next OFF1 only within an uninterrupted valid batch.
RawReading cachedOff = {0, 0, BUS_ERROR};
bool cachedOffValid = false;
float sensorQuantum();
bool bhCommand(uint8_t command);
RawReading readBH1750(bool ledOn);
Sample acquireSample();
const __FlashStringHelper* qualityLabel(Quality quality);
void printRaw(const RawReading& r);

// Blue loading animation: accumulate 1..8 pixels, then repeat.
constexpr unsigned long BLUE_STEP_MS = 150;
bool blueAnimationActive = false;
unsigned long blueAnimationStart = 0;
uint8_t lastBlueCount = 0;

void updateBlueAnimation() {
  if (!blueAnimationActive) return;
  uint8_t count = 1 + ((millis() - blueAnimationStart) / BLUE_STEP_MS) % NUM_PIXELS;
  if (count == lastBlueCount) return;
  lastBlueCount = count;
  for (uint8_t i = 0; i < NUM_PIXELS; ++i) {
    pixels.setPixelColor(i, i < count ? pixels.Color(0, 0, 255) : 0);
  }
  pixels.show();
}

// Service animation during existing waits without adding a new wait period.
void animatedDelay(unsigned long duration) {
  if (!blueAnimationActive) { delay(duration); return; }
  const unsigned long start = millis();
  while (millis() - start < duration) {
    updateBlueAnimation();
    delay(1);
  }
  updateBlueAnimation();
}

// Short sound cues are queued during sensing and played only between cycles.
// This avoids drawing buzzer current during an OFF/ON/OFF measurement.
constexpr int8_t SOUND_NONE = -1;
constexpr int8_t SOUND_CHANGE = 4;
constexpr int8_t SOUND_STARTUP = 5;
int8_t pendingSound = SOUND_NONE;

void queueSound(int8_t cue) {
  if (ENABLE_SOUND) pendingSound = cue;
}

void playPendingSound() {
  if (!ENABLE_SOUND || pendingSound == SOUND_NONE) return;
  const int8_t cue = pendingSound;
  pendingSound = SOUND_NONE;
  unsigned int first, second;
  switch (cue) {
    case 0: first = 784; second = 1047; break; // happy / clean
    case 1: first = 659; second = 587; break;  // getting dusty
    case 2: first = 523; second = 392; break;  // feeling dusty
    case 3: first = 330; second = 330; break;  // please clean me
    case SOUND_CHANGE: first = 880; second = 880; break;
    case SOUND_STARTUP: first = 523; second = 784; break;
    default: return;
  }
  // 160 ms total: fits the original 200 ms inter-cycle wait.
  tone(BUZZER_PIN, first, 60);
  animatedDelay(70);
  noTone(BUZZER_PIN);
  animatedDelay(20);
  tone(BUZZER_PIN, second, 60);
  animatedDelay(70);
  noTone(BUZZER_PIN);
}

void setWhiteLEDs(bool on) {
  digitalWrite(WHITE_LED_PIN, on ? HIGH : LOW);
  digitalWrite(WHITE_LED_PIN_2, on && ENABLE_SECOND_LED ? HIGH : LOW);
}

float sensorQuantum() { return 69.0f / (2.4f * MTREG); }
bool bhCommand(uint8_t command) {
  Wire.beginTransmission(BH1750_ADDRESS);
  Wire.write(command);
  return Wire.endTransmission() == 0;
}
RawReading readBH1750(bool ledOn) {
  setWhiteLEDs(ledOn);
  animatedDelay(15);
  RawReading r = {0, millis(), BUS_ERROR};
  if (!bhCommand(0x01) || !bhCommand(0x40 | (MTREG >> 5)) ||
      !bhCommand(0x60 | (MTREG & 31)) || !bhCommand(0x21)) return r;
  r.time = millis();
  animatedDelay((180UL * MTREG + 68) / 69 + 10);
  if (Wire.requestFrom(BH1750_ADDRESS, uint8_t(2)) != 2) return r;
  r.raw = uint16_t(Wire.read()) << 8;
  r.raw |= uint8_t(Wire.read());
  r.quality = r.raw >= 65530 ? SATURATED : OK;
  return r;
}
const __FlashStringHelper* qualityLabel(Quality q) {
  switch (q) {
    case OK: return F("OK");
    case BUS_ERROR: return F("I2C_ERROR");
    case SATURATED: return F("SATURATED");
    case AMBIENT_DRIFT: return F("AMBIENT_DRIFT");
    default: return F("NEGATIVE_SIGNAL");
  }
}
void printRaw(const RawReading& r) {
  if (r.quality == BUS_ERROR) Serial.print(F("NA"));
  else Serial.print(r.raw);
}
Sample acquireSample() {
  RawReading a = cachedOffValid ? cachedOff : readBH1750(false);
  RawReading b = readBH1750(true);
  RawReading c = readBH1750(false);
  setWhiteLEDs(false);
  Sample s = {NAN, NAN, NAN, OK};
  const float q = sensorQuantum();
  if (a.quality == BUS_ERROR || b.quality == BUS_ERROR || c.quality == BUS_ERROR) {
    s.quality = BUS_ERROR;
  } else if (a.quality == SATURATED || b.quality == SATURATED || c.quality == SATURATED) {
    s.quality = SATURATED;
  } else {
    unsigned long duration = c.time - a.time;
    float w = duration ? float(b.time - a.time) / float(duration) : 0.5f;
    w = constrain(w, 0.0f, 1.0f);
    s.ambient = (float(a.raw) + w * (float(c.raw) - float(a.raw))) * q;
    s.signal = float(b.raw) * q - s.ambient;
    s.drift = fabs(float(c.raw) - float(a.raw)) * q;
    if (s.drift > MAX_AMBIENT_DRIFT) s.quality = AMBIENT_DRIFT;
    else if (s.signal < -2.0f * q) s.quality = NEGATIVE_SIGNAL;
  }
  cachedOff = c;
  cachedOffValid = s.quality == OK;
  Serial.print(F("SAMPLE,off1=")); printRaw(a);
  Serial.print(F(",on=")); printRaw(b);
  Serial.print(F(",off2=")); printRaw(c);
  Serial.print(F(",ambient_lx=")); Serial.print(s.ambient, 3);
  Serial.print(F(",signal_lx=")); Serial.print(s.signal, 3);
  Serial.print(F(",drift_lx=")); Serial.print(s.drift, 3);
  Serial.print(F(",quality=")); Serial.println(qualityLabel(s.quality));
  return s;
}

// 3. Median of three: reject one outlier; require a consistent pair.
float trimmedMean(const float values[], float &centralSpread) {
  float sorted[SAMPLE_COUNT];
  for (uint8_t i = 0; i < SAMPLE_COUNT; ++i) sorted[i] = values[i];
  for (uint8_t i = 1; i < SAMPLE_COUNT; ++i) {
    float key = sorted[i];
    int j = i - 1;
    while (j >= 0 && sorted[j] > key) { sorted[j + 1] = sorted[j]; --j; }
    sorted[j + 1] = key;
  }
  centralSpread = min(sorted[1] - sorted[0], sorted[2] - sorted[1]);
  return sorted[1];
}
// 4. Fixed index mapping.
bool isEmptySignal(float signal) {
  return ENABLE_EMPTY_DETECTION &&
         fabs(signal - EMPTY_REFERENCE) <= EMPTY_TOLERANCE;
}
float rawIndex(float signal) {

  float index = 100.0f *
                (signal - CLEAN_REFERENCE) /
                (DUST_REFERENCE - CLEAN_REFERENCE);

  return constrain(index, 0.0f, 100.0f);
}
// 5. Original emotional state and feedback
int getMood(float index, int previousMood) {
  const float boundaries[3] = {25.0f, 50.0f, 75.0f};
  if (previousMood < 0 || previousMood > 3) {
    if (index < 25.0f) return 0;
    if (index < 50.0f) return 1;
    if (index < 75.0f) return 2;
    return 3;
  }
  int state = previousMood;
  while (state < 3 && index >= boundaries[state] + MOOD_HYSTERESIS) ++state;
  while (state > 0 && index < boundaries[state - 1] - MOOD_HYSTERESIS) --state;
  return state;
}
void showLights(float index, int mood) {
  blueAnimationActive = false;
  int count = constrain(int(ceil(index * NUM_PIXELS / 100.0f)), 1, int(NUM_PIXELS));
  uint32_t colour;
  switch (mood) {
    case 0: colour = pixels.Color(0, 255, 0); break;
    case 1: colour = pixels.Color(255, 180, 0); break;
    case 2: colour = pixels.Color(255, 70, 0); break;
    default: colour = pixels.Color(255, 0, 0); break;
  }
  for (uint8_t i = 0; i < NUM_PIXELS; ++i) pixels.setPixelColor(i, i < count ? colour : 0);
  pixels.show();
}
void drawHappyFace() {
  display.drawLine(29,31,35,23,SSD1306_WHITE);
  display.drawLine(35,23,41,23,SSD1306_WHITE);
  display.drawLine(41,23,47,31,SSD1306_WHITE);
  display.drawLine(81,31,87,23,SSD1306_WHITE);
  display.drawLine(87,23,93,23,SSD1306_WHITE);
  display.drawLine(93,23,99,31,SSD1306_WHITE);
  display.drawLine(53,39,59,45,SSD1306_WHITE);
  display.drawLine(59,45,69,45,SSD1306_WHITE);
  display.drawLine(69,45,75,39,SSD1306_WHITE);
}
void drawNeutralFace() {
  display.fillRoundRect(32,20,12,17,5,SSD1306_WHITE);
  display.fillRoundRect(84,20,12,17,5,SSD1306_WHITE);
  display.drawLine(56,44,72,44,SSD1306_WHITE);
  display.drawLine(56,45,72,45,SSD1306_WHITE);
}
void drawUncomfortableFace() {
  display.drawLine(29,19,46,24,SSD1306_WHITE);
  display.drawLine(82,24,99,19,SSD1306_WHITE);
  display.fillRoundRect(33,28,10,10,4,SSD1306_WHITE);
  display.fillRoundRect(85,28,10,10,4,SSD1306_WHITE);
  display.drawLine(53,48,59,42,SSD1306_WHITE);
  display.drawLine(59,42,69,42,SSD1306_WHITE);
  display.drawLine(69,42,75,48,SSD1306_WHITE);
}
void drawDustyFace() {
  display.drawLine(29,21,47,37,SSD1306_WHITE);
  display.drawLine(29,37,47,21,SSD1306_WHITE);
  display.drawLine(81,21,99,37,SSD1306_WHITE);
  display.drawLine(81,37,99,21,SSD1306_WHITE);
  display.drawRoundRect(57,40,14,10,4,SSD1306_WHITE);
}
void showFace(float index, int mood, bool hold, bool surfaceChanged) {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
  display.setCursor(4, 1);
  if (hold) display.print(F("HOLD: "));
  else if (surfaceChanged) display.print(F("Change: "));
  else display.print(F("Dust index: "));
  display.print(int(index + 0.5f)); display.print(F("/100"));
  display.drawFastHLine(0, 12, 128, SSD1306_WHITE);
  switch (mood) {
    case 0: drawHappyFace(); display.setCursor(25,55); display.print(F("Happy & clean")); break;
    case 1: drawNeutralFace(); display.setCursor(25,55); display.print(F("Getting dusty")); break;
    case 2: drawUncomfortableFace(); display.setCursor(25,55); display.print(F("Feeling dusty")); break;
    default: drawDustyFace(); display.setCursor(16,55); display.print(F("Please clean me!")); break;
  }
  display.display();
}
void showStatus(const __FlashStringHelper* message) {
  if (!oledReady) return;
  display.clearDisplay(); display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
  display.setCursor(20,2); display.print(F("DUST DIARY V5"));
  display.drawFastHLine(0,13,128,SSD1306_WHITE);
  drawNeutralFace(); display.setCursor(4,55); display.print(message);
  display.display();
}
// 6. OLED and NeoPixel state feedback.
void showBlueLights() {
  // Repeated change hints must not restart the loading animation.
  if (blueAnimationActive) return;
  blueAnimationActive = true;
  queueSound(SOUND_CHANGE); // once per loading animation
  blueAnimationStart = millis();
  lastBlueCount = 0;
  updateBlueAnimation();
}
void showDetecting(uint8_t completed) {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(20, 2); display.print(F("DUST DIARY V5"));
  display.drawFastHLine(0, 13, 128, SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(4, 23); display.print(F("Detecting"));
  display.setTextSize(1);
  display.setCursor(43, 50); display.print(F("Round "));
  display.print(completed); display.print(F("/3"));
  display.display();
}
void showDishChangeStatus(bool confirming) {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(20, 2); display.print(F("DUST DIARY V5"));
  display.drawFastHLine(0, 13, 128, SSD1306_WHITE);
  if (confirming) {
    display.setTextSize(2);
    display.setCursor(4, 19); display.print(F("Confirming"));
    display.setTextSize(1);
    display.setCursor(31, 37); display.print(F("dish change"));
    display.setCursor(22, 53); display.print(F("Detecting "));
    display.print(roundCount); display.print(F("/3"));
  } else {
    display.setCursor(31, 23); display.print(F("Dish change"));
    display.setTextSize(2);
    display.setCursor(16, 39); display.print(F("detected"));
  }
  display.setTextSize(1);
  display.display();
}
void showLockedResult() {
  if (!isfinite(displayedIndex)) return;
  showLights(displayedIndex, currentMood);
  showFace(displayedIndex, currentMood, false, false);
}
void beginAmbientCapture() {
  const bool alreadyDetected = (captureState == AMBIENT_CAPTURE || captureState == REMOVAL_CAPTURE) && roundCount == 0;
  if (captureState != REMOVAL_CAPTURE) captureState = AMBIENT_CAPTURE;
  roundCount = 0; // discard old or mixed dish rounds
  if (!alreadyDetected) {
    showBlueLights();
    showDishChangeStatus(false);
  }
  Serial.println(F("DISH CHANGE HINT: restart three rounds"));
}
void beginInitialCapture() {
  captureState = INITIAL_CAPTURE;
  pendingSound = SOUND_NONE;
  roundCount = 0;
  emptyStreak = 0;
  lockedReferenceSignal = NAN;
  // Keep the old colour, if any, until a new result has been measured.
  if (isfinite(displayedIndex)) showLights(displayedIndex, currentMood);
  else if (blueAnimationActive) {
    blueAnimationActive = false;
    pixels.clear(); pixels.show();
  }
  showDetecting(0);
}
// R + New Line explicitly starts three fresh rounds, not a calibration.
void readCommands() {
  static char command[8];
  static uint8_t length = 0;
  static bool overflow = false;
  while (Serial.available()) {
    char c = char(Serial.read());
    if (c == '\r' || c == '\n') {
      if (!overflow && length == 1 && (command[0] == 'R' || command[0] == 'r')) {
        beginInitialCapture();
        Serial.println(F("RESET REQUESTED: three fresh rounds"));
      }
      length = 0; overflow = false;
    } else if (length < sizeof(command)) command[length++] = c;
    else overflow = true;
  }
}
// Test signal changes relative to the median of the previously locked rounds.
// The displayed maximum is intentionally NOT the reference for swap detection.
bool changedEnough(float signal, float threshold) {
  return isfinite(lockedReferenceSignal) && fabs(signal - lockedReferenceSignal) >= threshold;
}
bool agreesOnChange(float a, float b, float threshold) {
  return changedEnough(a, threshold) && changedEnough(b, threshold) &&
         (a - lockedReferenceSignal) * (b - lockedReferenceSignal) > 0.0f &&
         fabs(a - b) <= STEP_AGREEMENT;
}
// When the old result is zero, three clearly positive rounds may unlock it
// even when their exact lux values differ. Do not use a single positive spike.
bool zeroRecoveryCandidate(float signal) {
  if (!isfinite(displayedIndex) || displayedIndex != 0.0f) return false;
  const float dustward = HIGHER_SIGNAL_MORE_DUST ?
      signal - CLEAN_REFERENCE : CLEAN_REFERENCE - signal;
  return dustward >= ZERO_EXIT_MARGIN;
}
bool opticalCandidate(float signal) {
  return zeroRecoveryCandidate(signal) || changedEnough(signal, OPTICAL_CHANGE_THRESHOLD);
}
bool opticalPairAgrees(float a, float b) {
  return (zeroRecoveryCandidate(a) && zeroRecoveryCandidate(b)) ||
         agreesOnChange(a, b, OPTICAL_CHANGE_THRESHOLD);
}
void finishCapture() {
  // Initial, ambient-hint and removal captures contain three fresh valid rounds.
  // Never veto their result using the previous dish's locked reference.
  bool confirmed = captureState == INITIAL_CAPTURE ||
                   captureState == AMBIENT_CAPTURE ||
                   captureState == REMOVAL_CAPTURE;
  if (captureState == OPTICAL_CAPTURE) {
    confirmed = opticalPairAgrees(rounds[0], rounds[1]) &&
                opticalPairAgrees(rounds[0], rounds[2]) &&
                opticalPairAgrees(rounds[1], rounds[2]);
  }
  if (confirmed) {
    float spread;
    lockedReferenceSignal = trimmedMean(rounds, spread);
    displayedIndex = max(rawIndex(rounds[0]), max(rawIndex(rounds[1]), rawIndex(rounds[2])));
    currentMood = getMood(displayedIndex, -1);
    queueSound(currentMood); // play only after a new result is locked
    Serial.println(F("THREE ROUNDS COMPLETE: maximum index locked"));
    for (uint8_t i = 0; i < ROUND_COUNT; ++i) {
      Serial.print(F("Round ")); Serial.print(i + 1);
      Serial.print(F(" signal lux: ")); Serial.print(rounds[i], 3);
      Serial.print(F(" index: ")); Serial.println(rawIndex(rounds[i]), 2);
    }
    Serial.print(F("Locked reference signal (median): ")); Serial.println(lockedReferenceSignal, 3);
  } else {
    Serial.println(F("CHANGE NOT CONFIRMED: previous result retained"));
  }
  captureState = LOCKED;
  roundCount = 0;
  showLockedResult();
}
void acceptRound(float measured) {
  if (captureState == LOCKED) {
    if (!ENABLE_OPTICAL_RETRIGGER || !opticalCandidate(measured)) {
      roundCount = 0;
      Serial.println(F("LOCKED: monitoring only"));
      return;
    }
    // First optical-only candidate is invisible to avoid UI flicker.
    captureState = OPTICAL_CAPTURE;
    roundCount = 0;
  }
  if (captureState == OPTICAL_CAPTURE && roundCount > 0) {
    for (uint8_t i = 0; i < roundCount; ++i) {
      if (!opticalPairAgrees(rounds[i], measured)) {
        roundCount = 0;
        captureState = LOCKED;
        showLockedResult();
        Serial.println(F("OPTICAL CANDIDATE REJECTED: locked index unchanged"));
        return;
      }
    }
  }
  rounds[roundCount++] = measured;
  Serial.print(F("Accepted detection round: ")); Serial.print(roundCount); Serial.println(F("/3"));
  if (roundCount == ROUND_COUNT) {
    finishCapture();
    return;
  }
  if (captureState == INITIAL_CAPTURE) {
    showDetecting(roundCount);
  } else if (captureState == AMBIENT_CAPTURE || captureState == REMOVAL_CAPTURE) {
    showDishChangeStatus(true);
  } else if (captureState == OPTICAL_CAPTURE && roundCount == 2) {
    // After two agreeing optical rounds, acknowledge a possible change.
    showBlueLights();
    showDishChangeStatus(true);
  }
}
void holdResult(const __FlashStringHelper* reason) {
  Serial.print(F("HOLD: ")); Serial.println(reason);
  if (captureState == OPTICAL_CAPTURE) {
    captureState = LOCKED;
    roundCount = 0;
    showLockedResult();
  }
  // Invalid rounds do not enter the maximum. Keep the current screen.
}
void waitNextCycle() {
  const unsigned long interval = BLANK_PIXELS_WHILE_SENSING ? 300UL : CYCLE_INTERVAL;
  const unsigned long started = millis();
  // Sound is serviced here, after acquisition, within the existing wait.
  playPendingSound();
  const unsigned long elapsed = millis() - started;
  if (elapsed < interval) animatedDelay(interval - elapsed);
}

// 7. Initialisation
void setup() {
  Serial.begin(115200);
  pinMode(WHITE_LED_PIN, OUTPUT);
  pinMode(WHITE_LED_PIN_2, OUTPUT);
  setWhiteLEDs(false);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  Wire.begin();
#ifdef WIRE_HAS_TIMEOUT
  Wire.setWireTimeout(25000, true);
#endif
  pixels.begin(); pixels.setBrightness(25); pixels.clear(); pixels.show();
  oledReady = display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS);
  showDetecting(0);
  Serial.println(F("DUST DIARY V5 - Dual LED and Sound"));
  Serial.println(HIGHER_SIGNAL_MORE_DUST ? F("Higher light = Higher dust index") : F("Lower light = Higher dust index"));
  Serial.println(F("Optional command: R (New Line) starts three fresh rounds"));
  Serial.print(F("Empty detection enabled: ")); Serial.println(ENABLE_EMPTY_DETECTION ? 1 : 0);
  Serial.print(F("Clean reference: ")); Serial.println(CLEAN_REFERENCE, 3);
  Serial.print(F("Dust reference: ")); Serial.println(DUST_REFERENCE, 3);
  Serial.print(F("Quantum (lux): ")); Serial.println(sensorQuantum(), 4);
  queueSound(SOUND_STARTUP);
  playPendingSound(); // one-time startup cue, before the first measurement
}

// 8. Main measurement cycle
void loop() {
  readCommands();
  ++cycleNumber;
  unsigned long started = millis();
  Serial.print(F("\n===== CYCLE ")); Serial.print(cycleNumber); Serial.println(F(" ====="));
  if (BLANK_PIXELS_WHILE_SENSING) { pixels.clear(); pixels.show(); }
  cachedOffValid = false; // Do not reuse OFF across cycle boundaries.
  float values[SAMPLE_COUNT];
  float sum = 0.0f, low = INFINITY, high = -INFINITY;
  uint8_t valid = 0, attempts = 0, streak = 0;
  while (valid < SAMPLE_COUNT && attempts < MAX_ATTEMPTS) {
    ++attempts;
    Sample s = acquireSample();
    if (s.quality == OK && isfinite(s.signal)) {
      if (isEmptySignal(s.signal)) {
        // Do not include empty-holder readings in a dish batch.
        cachedOffValid = false;
        valid = 0; streak = 0; sum = 0.0f; low = INFINITY; high = -INFINITY;
        roundCount = 0;
        if (emptyStreak < EMPTY_CONFIRM_SAMPLES) ++emptyStreak;
        if (emptyStreak >= EMPTY_CONFIRM_SAMPLES) {
          captureState = REMOVAL_CAPTURE;
          showBlueLights();
          showDishChangeStatus(false);
          Serial.println(F("DISH REMOVED: new capture pending"));
          holdResult(F("Waiting for new dish")); waitNextCycle(); return;
        }
      } else {
        emptyStreak = 0;
        values[valid++] = s.signal;
        ++streak; sum += s.signal;
        low = min(low, s.signal); high = max(high, s.signal);
      }
    } else {
      emptyStreak = 0; streak = 0;
      if (s.quality == AMBIENT_DRIFT) {
        // A hand shadow or room-light change can be a swap hint, not proof.
        // Discard earlier samples so the batch cannot straddle this event.
        valid = 0; sum = 0.0f; low = INFINITY; high = -INFINITY;
        Serial.println(F("AMBIENT EVENT: discard partial batch"));
        beginAmbientCapture();
      }
    }
    animatedDelay(SAMPLE_INTERVAL);
  }
  Serial.print(F("Valid samples: ")); Serial.println(valid);
  Serial.print(F("Attempts: ")); Serial.println(attempts);
  if (valid != SAMPLE_COUNT) {
    holdResult(F("Insufficient valid samples")); waitNextCycle(); return;
  }
  float average = sum / SAMPLE_COUNT;
  float centralSpread;
  float measured = trimmedMean(values, centralSpread);
  Serial.print(F("Minimum signal: ")); Serial.println(low, 3);
  Serial.print(F("Maximum signal: ")); Serial.println(high, 3);
  Serial.print(F("Signal range: ")); Serial.println(high - low, 3);
  Serial.print(F("Average signal: ")); Serial.println(average, 3);
  Serial.print(F("Trimmed mean (median of 3): ")); Serial.println(measured, 3);
  Serial.print(F("Trimmed spread (closest pair): ")); Serial.println(centralSpread, 3);
  Serial.print(F("Raw dust index: ")); Serial.println(rawIndex(average), 2);
  Serial.print(F("Trimmed dust index: ")); Serial.println(rawIndex(measured), 2);
  Serial.print(F("Signal change lux: "));
  Serial.println(isfinite(lockedReferenceSignal) ? fabs(measured - lockedReferenceSignal) : NAN, 3);
  Serial.print(F("Swap hint: ")); Serial.println(captureState == AMBIENT_CAPTURE || captureState == REMOVAL_CAPTURE ? 1 : 0);
  if (centralSpread > MAX_TRIMMED_SPREAD || streak < 2 || centralSpread > CHANGE_PAIR_SPREAD) {
    holdResult(F("Inconsistent central samples")); waitNextCycle(); return;
  }
  acceptRound(measured);
  Serial.print(F("Final dust index: "));
  if (isfinite(displayedIndex)) { Serial.print(displayedIndex, 1); Serial.println(F("/100")); }
  else Serial.println(F("Waiting for three rounds"));
  Serial.print(F("Round index status: "));
  if (measured < LOW_REFERENCE) Serial.println(F("BELOW_REFERENCE"));
  else if (measured > HIGH_REFERENCE) Serial.println(F("ABOVE_REFERENCE"));
  else Serial.println(F("IN_RANGE"));
  Serial.print(F("Cycle duration ms: ")); Serial.println(millis() - started);
  Serial.println(F("Quality: ACCEPTED"));
  waitNextCycle();
}
