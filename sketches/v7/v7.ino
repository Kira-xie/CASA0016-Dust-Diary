/* Dust Diary V7 - Emotional Interaction Edition
 * Arduino UNO | BH1750 0x23 | SSD1306 0x3C
 * White LEDs D4/D5 | 8 NeoPixels D6 | Piezo D7 | I2C A4/A5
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
// 1 = D4 only, 2 = D5 only, 3 = both. Serial 1/2/3 changes the test mode.
// References must be calibrated for the selected illumination mode.
constexpr uint8_t DEFAULT_LED_MODE = 3;
uint8_t ledMode = DEFAULT_LED_MODE;
constexpr bool ENABLE_SOUND = true; // false: mute all sound
constexpr uint8_t NEOPIXEL_PIN = 6;
constexpr uint8_t NUM_PIXELS = 8;
constexpr uint8_t BH1750_ADDRESS = 0x23;
constexpr uint8_t OLED_ADDRESS = 0x3C;
constexpr uint8_t MTREG = 254;
// Provisional reference endpoints. Set false for inverse mapping.
constexpr bool HIGHER_SIGNAL_MORE_DUST = true; // inferred from latest serial readings; verify with clean/dusty dishes
constexpr float LOW_REFERENCE = 59.250f; // provisional low endpoint
constexpr float HIGH_REFERENCE = 60.600f; // provisional high endpoint
constexpr float CLEAN_REFERENCE = HIGHER_SIGNAL_MORE_DUST ? LOW_REFERENCE : HIGH_REFERENCE;
constexpr float DUST_REFERENCE = HIGHER_SIGNAL_MORE_DUST ? HIGH_REFERENCE : LOW_REFERENCE;
constexpr float MAX_AMBIENT_DRIFT = 0.35f;
constexpr unsigned long CYCLE_INTERVAL = 200;
constexpr bool BLANK_PIXELS_WHILE_SENSING = false;

// Keep independent OFF-ON-OFF per flash; two flashes per round.
constexpr uint8_t SAMPLES_PER_ROUND = 2;
constexpr unsigned long CAPTURE_SETTLE_MS = 1000;
constexpr uint8_t ROUND_COUNT = 3;
constexpr float MOOD_HYSTERESIS = 3.0f;
static_assert(DEFAULT_LED_MODE >= 1 && DEFAULT_LED_MODE <= 3, "Invalid LED mode");

// Optional cover-open guard: closed cover was measured at 0 lux.
// This is an ambient-light hint, not a physical lid sensor.
// Disable if measuring with the cover open or if the closed cover leaks light.
constexpr bool ENABLE_LID_OPEN_GUARD = true;
constexpr float LID_OPEN_AMBIENT = 2.0f;
constexpr float LID_CLOSED_AMBIENT = 0.35f;

// Optional empty-holder detection. Enable ONLY after measuring the empty
// holder and checking that its interval is distinct from ALL dish signals.
constexpr bool ENABLE_EMPTY_DETECTION = false;
constexpr float EMPTY_REFERENCE = 0.0f; // placeholder, NOT measured
constexpr float EMPTY_TOLERANCE = 0.10f; // experimental starting point
constexpr uint8_t EMPTY_CONFIRM_SAMPLES = 2;
static_assert(MTREG >= 31 && MTREG <= 254, "Invalid MTreg");
static_assert(HIGH_REFERENCE > LOW_REFERENCE, "Invalid references");
static_assert(LID_OPEN_AMBIENT > LID_CLOSED_AMBIENT, "Invalid lid thresholds");

Adafruit_NeoPixel pixels(NUM_PIXELS, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);
Adafruit_SSD1306 display(128, 64, &Wire, -1);
bool oledReady = false;
float displayedIndex = NAN;
uint8_t emptyStreak = 0;
int currentMood = -1;
unsigned long cycleNumber = 0;
bool changingDish = false;
bool confirmingDish = false;
bool captureReady = false;
unsigned long captureStartedAt = 0;
// Small accumulators only; no extra OLED buffer or large sample arrays.
bool resultLocked = false;
uint8_t sampleCount = 0, roundCount = 0;
float roundSum = 0.0f;
float roundSignals[ROUND_COUNT];
float sessionMin = INFINITY, sessionMax = -INFINITY;

// 2. Raw BH1750 acquisition
enum Quality : uint8_t { OK, BUS_ERROR, SATURATED, AMBIENT_DRIFT, NEGATIVE_SIGNAL };
struct RawReading { uint16_t raw; unsigned long time; Quality quality; };
struct Sample { float signal, ambient, drift, ambientPeak; Quality quality; };
// Fresh OFF1 and OFF2 for every flash: UI/sound can change between flashes.
float sensorQuantum();
bool bhCommand(uint8_t command);
RawReading readBH1750(bool ledOn);
Sample acquireSample();
const __FlashStringHelper* qualityLabel(Quality quality);
void printRaw(const RawReading& r);
void beginDishChange();
void showDishChangeStatus(bool confirming);
void observeCoverBeforeFlash(const RawReading& off);
void clearCapture();
void clearPartialRound();

void clearPartialRound() {
  sampleCount = 0;
  roundSum = 0.0f;
}

void clearCapture() {
  clearPartialRound();
  roundCount = 0;
  sessionMin = INFINITY;
  sessionMax = -INFINITY;
  resultLocked = false;
}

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

// V8: short emotional cues. Same nominal 160 ms budget as V7.
// Played only at the existing safe V7 call sites, never during acquisition.
constexpr int8_t SOUND_NONE = -1;
constexpr int8_t SOUND_CHANGE = 4;
constexpr int8_t SOUND_STARTUP = 5;
constexpr int8_t SOUND_THANKS = 6;
int8_t pendingSound = SOUND_NONE;

void queueSound(int8_t cue) {
  if (ENABLE_SOUND) pendingSound = cue;
}

void petNote(unsigned int hz, uint8_t duration, uint8_t gap) {
  tone(BUZZER_PIN, hz, duration > 5 ? duration - 5 : duration);
  animatedDelay(duration);
  noTone(BUZZER_PIN);
  if (gap) animatedDelay(gap);
}
void playPendingSound() {
  if (!ENABLE_SOUND || pendingSound == SOUND_NONE) return;
  const int8_t cue = pendingSound;
  pendingSound = SOUND_NONE;
  switch (cue) {
    case 0: // happy chirp
      petNote(784, 50, 5); petNote(988, 50, 5); petNote(1175, 50, 0); break;
    case 1: // curious rising question
      petNote(587, 70, 20); petNote(740, 70, 0); break;
    case 2: // little sneeze
      petNote(659, 40, 5); petNote(1047, 45, 5); petNote(440, 65, 0); break;
    case 3: // gentle descending request
      petNote(523, 50, 5); petNote(392, 50, 5); petNote(330, 50, 0); break;
    case SOUND_CHANGE:
      petNote(880, 70, 20); petNote(660, 70, 0); break;
    case SOUND_STARTUP:
      petNote(523, 50, 5); petNote(659, 50, 5); petNote(784, 50, 0); break;
    case SOUND_THANKS:
      petNote(659, 35, 5); petNote(784, 35, 5);
      petNote(988, 35, 5); petNote(1319, 35, 5); break;
    default: break;
  }
}

void setWhiteLEDs(bool on) {
  digitalWrite(WHITE_LED_PIN, on && (ledMode & 1) ? HIGH : LOW);
  digitalWrite(WHITE_LED_PIN_2, on && (ledMode & 2) ? HIGH : LOW);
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
  RawReading a = readBH1750(false);
  observeCoverBeforeFlash(a);
  if (a.quality != OK || (!resultLocked && !captureReady)) {
    setWhiteLEDs(false);
    return {NAN, NAN, NAN, a.quality == BUS_ERROR ? NAN : a.raw * sensorQuantum(), a.quality};
  }
  RawReading b = readBH1750(true);
  RawReading c = readBH1750(false);
  setWhiteLEDs(false);
  Sample s = {NAN, NAN, NAN, NAN, OK};
  const float q = sensorQuantum();
  // OFF readings indicate cover state independently of the ON measurement.
  if (a.quality != BUS_ERROR && c.quality != BUS_ERROR) {
    s.ambientPeak = max(a.raw, c.raw) * q;
  } else if (a.quality != BUS_ERROR) {
    s.ambientPeak = a.raw * q;
  } else if (c.quality != BUS_ERROR) {
    s.ambientPeak = c.raw * q;
  }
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
  Serial.print(F("SAMPLE,off1=")); printRaw(a);
  Serial.print(F(",on=")); printRaw(b);
  Serial.print(F(",off2=")); printRaw(c);
  Serial.print(F(",ambient_lx=")); Serial.print(s.ambient, 3);
  Serial.print(F(",ambient_peak_lx=")); Serial.print(s.ambientPeak, 3);
  Serial.print(F(",signal_lx=")); Serial.print(s.signal, 3);
  Serial.print(F(",drift_lx=")); Serial.print(s.drift, 3);
  Serial.print(F(",quality=")); Serial.println(qualityLabel(s.quality));
  return s;
}

// 3. Fixed index mapping.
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
// 4. Original emotional state and feedback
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

// 4b. V8 pet interaction; no extra OLED framebuffer or dynamic Strings.
constexpr bool ENABLE_PET_ANIMATION = true;
constexpr unsigned long PET_IDLE_MS = 8000;
// UI-only celebration thresholds; never used by the sensor or index mapping.
constexpr float THANKS_OLD_MIN = 50.0f;
constexpr float THANKS_NEW_MAX = 25.0f;
constexpr float THANKS_MIN_DROP = 30.0f;
unsigned long lastPetAnimationAt = 0;
bool celebrationPending = false;
uint8_t lastResultMode = 0;

void petLine(int x1, int y1, int x2, int y2) {
  display.drawLine(x1, y1, x2, y2, SSD1306_WHITE);
}
void petSpark(int x, int y) {
  petLine(x-3,y,x+3,y); petLine(x,y-3,x,y+3);
}
void petHeart(int x, int y, uint8_t r) {
  display.fillCircle(x-r, y, r, SSD1306_WHITE);
  display.fillCircle(x+r, y, r, SSD1306_WHITE);
  display.fillTriangle(x-2*r, y+1, x+2*r, y+1, x, y+2*r+3, SSD1306_WHITE);
}
void petEye(int x, int y, int glance) {
  display.fillRoundRect(x-7,y,14,19,6,SSD1306_WHITE);
  display.fillCircle(x+glance,y+6,3,SSD1306_BLACK);
}
void petSmile() {
  petLine(52,37,76,37); petLine(52,37,57,44);
  petLine(57,44,71,44); petLine(71,44,76,37);
}
void drawHappyFace(uint8_t frame) {
  if (frame) {
    petLine(27,29,45,29); petLine(83,29,101,29);
  } else {
    petLine(27,30,32,23); petLine(32,23,40,23); petLine(40,23,45,30);
    petLine(83,30,88,23); petLine(88,23,96,23); petLine(96,23,101,30);
  }
  petSmile();
  petLine(21,34,24,37); petLine(27,34,30,37);
  petLine(98,34,101,37); petLine(104,34,107,37);
  petSpark(13,22); petSpark(115,22);
}
void drawNeutralFace(uint8_t frame) {
  int glance = frame == 1 ? -3 : frame == 2 ? 3 : 0;
  petEye(36,19,glance); petEye(92,22,glance);
  petLine(55,43,60,40); petLine(60,40,68,43); petLine(68,43,73,41);
  if (frame) { display.setCursor(111,18); display.print(F("?")); }
}
void drawUncomfortableFace(uint8_t frame) {
  if (frame == 2) { // sneeze burst
    petLine(23,20,44,29); petLine(44,29,23,37);
    petLine(105,20,84,29); petLine(84,29,105,37);
    display.drawRoundRect(52,31,24,17,7,SSD1306_WHITE);
    petLine(11,24,17,28); petLine(11,39,17,35);
    petLine(111,28,117,24); petLine(111,35,117,39);
    display.fillCircle(47,45,1,SSD1306_WHITE);
    display.fillCircle(81,46,1,SSD1306_WHITE);
  } else { // uncomfortable, then inhale
    petLine(27,20,44,24); petLine(84,24,101,20);
    petLine(28,29,36,33); petLine(36,33,44,29);
    petLine(84,29,92,33); petLine(92,33,100,29);
    display.drawCircle(64,40,frame == 1 ? 7 : 4,SSD1306_WHITE);
  }
}
void drawDustyFace(uint8_t frame) {
  petLine(27,24,44,18); petLine(84,18,101,24);
  petEye(36,27,0); petEye(92,27,0);
  petLine(53,48,59,41); petLine(59,41,69,41); petLine(69,41,75,48);
  int y = 31 + 5 * frame;
  petLine(109,y-5,105,y+1); petLine(109,y-5,113,y+1);
  display.drawCircle(109,y+2,4,SSD1306_WHITE);
}
void drawResultFrame(float index, int mood, bool hold, bool surfaceChanged, uint8_t frame) {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
  display.setCursor(2,1);
  if (hold) display.print(F("HOLD: "));
  else if (surfaceChanged) display.print(F("Change: "));
  else display.print(F("Dust: "));
  display.print(int(index+0.5f)); display.print(F("/100"));
  // All six cells are full only on a successfully locked result.
  if (!hold && !surfaceChanged && resultLocked) {
    for (uint8_t i=0;i<6;++i) display.fillRect(90+i*6,3,4,5,SSD1306_WHITE);
  }
  display.drawFastHLine(0,12,128,SSD1306_WHITE);
  switch (mood) {
    case 0: drawHappyFace(frame); display.setCursor(37,55); display.print(F("So fresh!")); break;
    case 1: drawNeutralFace(frame); display.setCursor(13,55); display.print(F("A little dusty...")); break;
    case 2: drawUncomfortableFace(frame); display.setCursor(frame == 1 ? 34 : 43,55);
      display.print(frame == 2 ? F("ACHOO!!") : frame == 1 ? F("Ah... Ah...") : F("Achoo!")); break;
    default: drawDustyFace(frame); display.setCursor(34,55); display.print(F("Bath time?")); break;
  }
  display.display();
}
void showFace(float index, int mood, bool hold, bool surfaceChanged) {
  drawResultFrame(index,mood,hold,surfaceChanged,0);
}
void showThanksFrame(uint8_t frame) {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
  display.setCursor(34,2); display.print(F("THANK YOU!"));
  display.drawFastHLine(0,12,128,SSD1306_WHITE);
  uint8_t r = frame ? 5 : 4;
  petHeart(36,25,r); petHeart(92,25,r); petSmile();
  if (frame) { petSpark(14,22); petSpark(114,42); }
  else { petSpark(14,42); petSpark(114,22); }
  display.setCursor(25,55); display.print(F("Much better!"));
  display.display();
}
// Called ONLY after the normal inter-cycle wait, and ONLY when locked.
// No new pet animation or buzzer is run inside a formal OFF-ON-OFF acquisition.
// Restore normal face before resuming monitoring; the animation adds time to
// locked monitoring only, never to the six-flash formal capture algorithm.
void servicePetAnimation() {
  if (!ENABLE_PET_ANIMATION || !resultLocked || changingDish || !oledReady || !isfinite(displayedIndex)) {
    if (!resultLocked || !ENABLE_PET_ANIMATION || !oledReady) celebrationPending = false;
    return;
  }
  if (celebrationPending) {
    celebrationPending = false;
    for (uint8_t i=0;i<4;++i) { showThanksFrame(i & 1); delay(400); }
  } else {
    if (millis()-lastPetAnimationAt < PET_IDLE_MS) return;
    switch (currentMood) {
      case 0: drawResultFrame(displayedIndex,0,false,false,1); delay(140); break;
      case 1:
        drawResultFrame(displayedIndex,1,false,false,1); delay(260);
        drawResultFrame(displayedIndex,1,false,false,2); delay(260); break;
      case 2:
        drawResultFrame(displayedIndex,2,false,false,1); delay(300);
        drawResultFrame(displayedIndex,2,false,false,2); delay(350); break;
      case 3:
        drawResultFrame(displayedIndex,3,false,false,1); delay(210);
        drawResultFrame(displayedIndex,3,false,false,2); delay(210); break;
      default: return;
    }
  }
  showFace(displayedIndex,currentMood,false,false);
  delay(150); // display load settles before resuming locked monitoring
  lastPetAnimationAt = millis();
}
// 5. OLED and NeoPixel state feedback.
void showBlueLights() {
  // Repeated change hints must not restart the loading animation.
  if (blueAnimationActive) return;
  blueAnimationActive = true;
  blueAnimationStart = millis();
  lastBlueCount = 0;
  updateBlueAnimation();
}
void showDetecting() {
  if (!oledReady) return;
  const uint8_t done = roundCount*SAMPLES_PER_ROUND+sampleCount;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE); display.setTextSize(1);
  display.setCursor(34,2); display.print(F("DUST DIARY"));
  display.drawFastHLine(0,13,128,SSD1306_WHITE);
  petEye(38,17,0); petEye(90,17,0);
  display.fillCircle(56,36,1,SSD1306_WHITE);
  display.fillCircle(64,36,1,SSD1306_WHITE);
  display.fillCircle(72,36,1,SSD1306_WHITE);
  // Real accepted sample count, not a timed animation.
  for (uint8_t i=0;i<6;++i) {
    const uint8_t x = 8+i*19;
    display.drawRect(x,43,17,7,SSD1306_WHITE);
    if (i<done) display.fillRect(x+2,45,13,3,SSD1306_WHITE);
  }
  display.setCursor(10,55); display.print(F("Checking dust "));
  display.print(done); display.print(F("/6"));
  display.display();
}
void showDishChangeStatus(bool confirming) {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE); display.setTextSize(1);
  display.setCursor(34,2); display.print(F("DUST DIARY"));
  display.drawFastHLine(0,13,128,SSD1306_WHITE);
  petEye(36,19,0); petEye(92,19,0);
  petLine(56,40,60,44); petLine(60,44,68,44); petLine(68,44,72,40);
  if (confirming) {
    display.setCursor(16,48); display.print(F("Getting ready..."));
    display.setCursor(22,56); display.print(F("Keep lid closed"));
  } else {
    display.setCursor(28,48); display.print(F("Dish change!"));
    display.setCursor(13,56); display.print(F("Close lid to scan"));
  }
  display.display();
}
// Start the original blue animation and dish-change screen once per event.
void beginDishChange() {
  clearCapture();
  celebrationPending = false;
  captureReady = false;
  if (!changingDish) {
    changingDish = true;
    confirmingDish = false;
    showBlueLights();
    queueSound(SOUND_CHANGE);
    showDishChangeStatus(false);
    Serial.println(F("DISH CHANGE HINT: cover open or ambient drift"));
  } else if (confirmingDish) {
    confirmingDish = false;
    showDishChangeStatus(false);
  }
}

// A bright OFF reading means ambient light, not dust. Keep the change
// screen while the cover is open. Show confirmation only when it is dark again.
void observeCoverBeforeFlash(const RawReading& off) {
  if (off.quality == BUS_ERROR) return;
  const float lux = off.raw * sensorQuantum();
  if (ENABLE_LID_OPEN_GUARD &&
      (lux >= LID_OPEN_AMBIENT || (!resultLocked && lux > LID_CLOSED_AMBIENT))) {
    beginDishChange();
  }
}

void beginInitialCapture() {
  clearCapture();
  celebrationPending = false;
  lastResultMode = 0; // manual reset / lighting-mode change cannot trigger thanks
  changingDish = false;
  confirmingDish = false;
  pendingSound = SOUND_NONE;
  emptyStreak = 0;
  captureReady = false;
  showBlueLights();
  showDetecting();
}

// Startup, R, and post-change share the same pre-capture sequence.
// Never count the cover-check reading or any reading during settling.
void prepareCapture() {
  RawReading off = readBH1750(false);
  setWhiteLEDs(false);
  if (off.quality == BUS_ERROR) {
    Serial.println(F("HOLD: I2C_ERROR during cover check"));
    return;
  }
  if (ENABLE_LID_OPEN_GUARD && off.raw * sensorQuantum() > LID_CLOSED_AMBIENT) {
    beginDishChange();
    return;
  }
  if (off.quality != OK) return;
  captureStartedAt = millis();
  if (changingDish) {
    confirmingDish = true;
  }
  showDishChangeStatus(true);
  showBlueLights();
  playPendingSound();
  animatedDelay(CAPTURE_SETTLE_MS);
  // Same OLED content in all capture paths; the first fresh OFF reading
  // checks that the lid is still closed after the settling period.
  showDetecting();
  captureReady = true;
  Serial.println(F("CAPTURE READY: three fresh rounds"));
}

// R restarts capture; 1/2/3 select illumination. No automatic calibration.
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
      } else if (!overflow && length == 1 && command[0] >= '1' && command[0] <= '3') {
        ledMode = uint8_t(command[0] - '0');
        beginInitialCapture();
        Serial.print(F("LED mode: ")); Serial.println(ledMode);
        Serial.println(F("Use mode-specific calibration; compare raw lux first."));
      }
      length = 0; overflow = false;
    } else if (length < sizeof(command)) command[length++] = c;
    else overflow = true;
  }
}
// Each round uses a mean BEFORE the index mapping (no clipping bias per flash).
// Average the three round means before index mapping (no per-round clipping bias).
void acceptSample(float signal) {
  if (resultLocked) {
    Serial.print(F("LOCKED: monitoring only, signal lux: "));
    Serial.println(signal, 4);
    if (BLANK_PIXELS_WHILE_SENSING && isfinite(displayedIndex)) {
      showLights(displayedIndex, currentMood);
    }
    return;
  }
  roundSum += signal;
  ++sampleCount;
  // Range of accepted flash values; includes any valid flash from a discarded
  // partial round after an ordinary sensor fault. Label it accordingly.
  sessionMin = min(sessionMin, signal);
  sessionMax = max(sessionMax, signal);
  Serial.print(F("Round ")); Serial.print(roundCount + 1);
  Serial.print(F(" sample ")); Serial.print(sampleCount);
  Serial.print(F("/")); Serial.print(SAMPLES_PER_ROUND);
  Serial.print(F(" lux: ")); Serial.println(signal, 4);
  if (sampleCount < SAMPLES_PER_ROUND) {
    showDetecting(); // V8: one real cell per accepted flash
    return;
  }

  const float measured = roundSum / SAMPLES_PER_ROUND;
  clearPartialRound();
  roundSignals[roundCount++] = measured;
  Serial.print(F("Round average signal lux: ")); Serial.println(measured, 4);
  Serial.print(F("Round dust index: ")); Serial.println(rawIndex(measured), 2);
  if (roundCount < ROUND_COUNT) {
    showDetecting();
    return;
  }

  float total = 0.0f;
  float lo = INFINITY, hi = -INFINITY;
  Serial.println(F("THREE ROUNDS COMPLETE: mean index locked"));
  Serial.print(F("LED mode: ")); Serial.println(ledMode);
  for (uint8_t i = 0; i < ROUND_COUNT; ++i) {
    const float value = roundSignals[i];
    const float index = rawIndex(value);
    total += value;
    lo = min(lo, value);
    hi = max(hi, value);
    Serial.print(F("Round ")); Serial.print(i + 1);
    Serial.print(F(" mean lux: ")); Serial.print(value, 4);
    Serial.print(F(" index: ")); Serial.println(index, 2);
  }
  const float meanSignal = total / ROUND_COUNT;
  const float meanIndex = rawIndex(meanSignal);
  Serial.print(F("Session mean signal lux: ")); Serial.println(meanSignal, 4);
  Serial.print(F("Round mean range lux: ")); Serial.println(hi - lo, 4);
  Serial.print(F("Observed valid flash range lux: ")); Serial.println(sessionMax - sessionMin, 4);
  Serial.print(F("Final dust index: ")); Serial.print(meanIndex, 1); Serial.println(F("/100"));
  Serial.println(F("Quality: ACCEPTED (not a dust classification guarantee)"));

  // Previous value is used ONLY to decide whether to celebrate.
  // Never blend it into the new measurement.
  celebrationPending = changingDish && lastResultMode == ledMode &&
      isfinite(displayedIndex) && displayedIndex >= THANKS_OLD_MIN &&
      meanIndex <= THANKS_NEW_MAX && displayedIndex-meanIndex >= THANKS_MIN_DROP;
  displayedIndex = meanIndex;
  lastResultMode = ledMode;
  currentMood = getMood(displayedIndex, -1);
  resultLocked = true;
  showLights(displayedIndex, currentMood);
  showFace(displayedIndex, currentMood, false, false);
  Serial.print(F("Confirmed closed to display ms: ")); Serial.println(millis() - captureStartedAt);
  lastPetAnimationAt = millis();
  queueSound(celebrationPending ? SOUND_THANKS : currentMood);
  if (celebrationPending) Serial.println(F("PET: celebrating a lower optical index"));
  changingDish = false;
  confirmingDish = false;
}

void holdResult(const __FlashStringHelper* reason) {
  // Do not mix completed rounds across an acquisition fault.
  if (!resultLocked) {
    clearCapture(); captureReady = false;
    // Reset visible progress immediately, but never overwrite the open-lid prompt.
    if (!changingDish || confirmingDish) showDetecting();
  }
  Serial.print(F("HOLD: ")); Serial.println(reason);
  if (resultLocked && BLANK_PIXELS_WHILE_SENSING && isfinite(displayedIndex)) {
    showLights(displayedIndex, currentMood);
  }
}

void waitNextCycle() {
  const unsigned long interval = BLANK_PIXELS_WHILE_SENSING ? 300UL : CYCLE_INTERVAL;
  const unsigned long started = millis();
  // Sound is serviced here, after acquisition, within the existing wait.
  playPendingSound();
  const unsigned long elapsed = millis() - started;
  if (elapsed < interval) animatedDelay(interval - elapsed);
  servicePetAnimation(); // V8: only active after the result is locked
}

// 6. Initialisation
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
  beginInitialCapture();
  Serial.println(F("DUST DIARY V7)"));
  Serial.print(F("OLED init: ")); Serial.println(oledReady ? F("OK") : F("FAILED"));
  Serial.println(HIGHER_SIGNAL_MORE_DUST ? F("Higher light = Higher dust index") : F("Lower light = Higher dust index"));
  Serial.println(F("Commands (New Line): R = restart; 1 = D4; 2 = D5; 3 = both"));
  Serial.print(F("Lid-open guard enabled: ")); Serial.println(ENABLE_LID_OPEN_GUARD ? 1 : 0);
  Serial.print(F("Cover open threshold lux: ")); Serial.println(LID_OPEN_AMBIENT, 3);
  Serial.print(F("Cover closed threshold lux: ")); Serial.println(LID_CLOSED_AMBIENT, 3);
  Serial.print(F("Empty detection enabled: ")); Serial.println(ENABLE_EMPTY_DETECTION ? 1 : 0);
  Serial.print(F("Clean reference: ")); Serial.println(CLEAN_REFERENCE, 3);
  Serial.print(F("Dust reference: ")); Serial.println(DUST_REFERENCE, 3);
  Serial.print(F("LED mode: ")); Serial.println(ledMode);
  Serial.println(F("References are provisional; calibrate for selected LED mode."));
  Serial.print(F("Quantum (lux): ")); Serial.println(sensorQuantum(), 4);
  queueSound(SOUND_STARTUP);
  playPendingSound(); // one-time startup cue, before the first measurement
}

// 7. One flash per cycle; lock after three rounds. Continue lid monitoring.
void loop() {
  readCommands();
  if (!resultLocked && !captureReady) {
    prepareCapture();
    playPendingSound();
    return;
  }
  // Repeat the same original 1..8 animation phase at the start of each
  // capture flash, regardless of how long the lid was open or when R was sent.
  // This reduces differences in the pixel load profile; it is not constant current.
  if (!resultLocked) {
    showBlueLights();
    blueAnimationStart = millis();
    lastBlueCount = 0;
    updateBlueAnimation();
  }
  ++cycleNumber;
  const unsigned long started = millis();
  Serial.print(F("\n===== FLASH ")); Serial.print(cycleNumber); Serial.println(F(" ====="));

  if (BLANK_PIXELS_WHILE_SENSING && resultLocked) { pixels.clear(); pixels.show(); }

  Sample s = acquireSample();

  // Check ambient light before mapping any signal to the dust index.
  // This also catches an open cover with stable ambient light (drift = 0).
  if (ENABLE_LID_OPEN_GUARD && isfinite(s.ambientPeak) &&
      (s.ambientPeak >= LID_OPEN_AMBIENT ||
       (!resultLocked && s.ambientPeak > LID_CLOSED_AMBIENT))) {
    emptyStreak = 0;
    beginDishChange();
    holdResult(F("Cover open / ambient light above limit"));
  } else if (s.quality == AMBIENT_DRIFT) {
    emptyStreak = 0;
    beginDishChange();
    holdResult(F("Ambient drift; waiting for stable light"));
  } else if (!resultLocked && !captureReady) {
    holdResult(F("Capture reset; discard this flash"));
  } else if (s.quality != OK || !isfinite(s.signal)) {
    emptyStreak = 0;
    holdResult(qualityLabel(s.quality));
  } else if (isEmptySignal(s.signal)) {
    if (emptyStreak < EMPTY_CONFIRM_SAMPLES) ++emptyStreak;
    if (emptyStreak >= EMPTY_CONFIRM_SAMPLES) beginDishChange();
    holdResult(F("Possible empty holder"));
  } else {
    emptyStreak = 0;
    acceptSample(s.signal);
  }

  Serial.print(F("Flash duration ms: ")); Serial.println(millis() - started);
  waitNextCycle();
}
