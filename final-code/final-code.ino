/* Dust Diary - Session Baseline
 * Reconstructed from the accessible V7 source and V8 feature record.
 * Arduino UNO R3 / BH1750 0x23 / SSD1306 0x3C
 * Red LEDs D4/D5, NeoPixel D6, buzzer D7, I2C A4/A5.
 * First completed measurement after boot = known clean dish (user protocol).
 * No extra startup wait, calibration screen, or automatic baseline tracking.
 * The relative optical index is not dust mass or PM concentration.
 */
#include <Arduino.h>
#include <Wire.h>
#include <math.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_NeoPixel.h>

// Hardware / optical settings
constexpr uint8_t LED1 = 4, LED2 = 5, PIXEL_PIN = 6, BUZZER_PIN = 7;
constexpr uint8_t NUM_PIXELS = 8, BH_ADDRESS = 0x23, OLED_ADDRESS = 0x3C;
constexpr uint8_t MTREG = 254;
constexpr bool HIGHER_SIGNAL_MORE_DUST = true;
constexpr float DUST_SIGNAL_RANGE = 1.0f;  // 1.3 lux above baseline = 100
constexpr uint8_t SAMPLES_PER_ROUND = 2, ROUND_COUNT = 3;
constexpr uint8_t TOTAL_SAMPLES = SAMPLES_PER_ROUND * ROUND_COUNT;
constexpr float MAX_AMBIENT_DRIFT = 0.35f;
constexpr float LID_OPEN_AMBIENT = 2.0f, LID_CLOSED_AMBIENT = 0.35f;
constexpr unsigned long CYCLE_INTERVAL = 200, BLUE_STEP_MS = 150;
constexpr unsigned long DISH_SETTLE_MS = 1000; // normal post-closure settling, not startup warm-up
constexpr bool ENABLE_SOUND = true;
static_assert(DUST_SIGNAL_RANGE > 0, "Invalid calibration span");
static_assert(MTREG >= 31 && MTREG <= 254, "Invalid MTreg");
Adafruit_NeoPixel pixels(NUM_PIXELS, PIXEL_PIN, NEO_GRB + NEO_KHZ800);
Adafruit_SSD1306 display(128, 64, &Wire, -1);
bool oledReady = false;

// The only clean reference used for index mapping; reset by power cycle only.
float sessionBaseline = NAN;
float displayedIndex = NAN;
float roundSignals[ROUND_COUNT];
float roundSum = 0.0f;
uint8_t sampleCount = 0, roundCount = 0;
float sessionMin = INFINITY, sessionMax = -INFINITY;
bool resultLocked = false, changingDish = false, confirmingDish = false;
unsigned long closeTime = 0, cycleNumber = 0;
int currentMood = -1;

// Explicit declarations for Arduino's sketch preprocessor.
enum Quality : uint8_t { OK, BUS_ERROR, SATURATED, AMBIENT_DRIFT, NEGATIVE_SIGNAL };
struct RawReading { uint16_t raw; unsigned long time; Quality quality; };
struct Sample { float signal, ambient, drift, ambientPeak; Quality quality; };
RawReading readBH1750(bool ledOn);
Sample acquireSample();
void animatedDelay(unsigned long duration);
void printRaw(const RawReading &r);
const __FlashStringHelper* qualityLabel(Quality q);

float rawIndex(float signal) {
  if (!isfinite(sessionBaseline) || !isfinite(signal)) return NAN;
  const float delta = HIGHER_SIGNAL_MORE_DUST ? signal - sessionBaseline : sessionBaseline - signal;
  return constrain(100.0f * delta / DUST_SIGNAL_RANGE, 0.0f, 100.0f);
}
void clearPartialRound() { sampleCount = 0; roundSum = 0.0f; }
void clearCapture() {
  clearPartialRound(); roundCount = 0;
  sessionMin = INFINITY; sessionMax = -INFINITY; resultLocked = false;
  // IMPORTANT: never clear sessionBaseline here.
}

// Optical acquisition: fresh OFF1 / ON / OFF2 for each valid flash.
void setDetectionLEDs(bool on) {
  digitalWrite(LED1, on ? HIGH : LOW); digitalWrite(LED2, on ? HIGH : LOW);
}
float sensorQuantum() { return 69.0f / (2.4f * MTREG); }
bool bhCommand(uint8_t command) {
  Wire.beginTransmission(BH_ADDRESS); Wire.write(command); return Wire.endTransmission() == 0;
}
RawReading readBH1750(bool ledOn) {
  setDetectionLEDs(ledOn); animatedDelay(15);
  RawReading r = {0, millis(), BUS_ERROR};
  if (!bhCommand(0x01) || !bhCommand(0x40 | (MTREG >> 5)) ||
      !bhCommand(0x60 | (MTREG & 31)) || !bhCommand(0x21)) return r;
  r.time = millis();
  animatedDelay((180UL * MTREG + 68) / 69 + 10);
  if (Wire.requestFrom(BH_ADDRESS, uint8_t(2)) != 2) return r;
  r.raw = uint16_t(Wire.read()) << 8; r.raw |= uint8_t(Wire.read());
  r.quality = r.raw >= 65530 ? SATURATED : OK; return r;
}
const __FlashStringHelper* qualityLabel(Quality q) {
  switch (q) {
    case OK: return F("OK"); case BUS_ERROR: return F("I2C_ERROR");
    case SATURATED: return F("SATURATED"); case AMBIENT_DRIFT: return F("AMBIENT_DRIFT");
    default: return F("NEGATIVE_SIGNAL");
  }
}
void printRaw(const RawReading &r) {
  if (r.quality == BUS_ERROR) Serial.print(F("NA")); else Serial.print(r.raw);
}
Sample acquireSample() {
  // Restore the original blue loading animation during integration waits.
  // Changing pixel load/light may influence optical measurements; verify on hardware.
  RawReading a = readBH1750(false), b = readBH1750(true), c = readBH1750(false);
  setDetectionLEDs(false);
  Sample s = {NAN, NAN, NAN, NAN, OK};
  const float q = sensorQuantum();
  if (a.quality != BUS_ERROR && c.quality != BUS_ERROR) s.ambientPeak = max(a.raw,c.raw)*q;
  else if (a.quality != BUS_ERROR) s.ambientPeak = a.raw*q;
  else if (c.quality != BUS_ERROR) s.ambientPeak = c.raw*q;
  if (a.quality == BUS_ERROR || b.quality == BUS_ERROR || c.quality == BUS_ERROR) s.quality = BUS_ERROR;
  else if (a.quality == SATURATED || b.quality == SATURATED || c.quality == SATURATED) s.quality = SATURATED;
  else {
    unsigned long duration = c.time - a.time;
    float w = duration ? float(b.time-a.time)/float(duration) : 0.5f;
    w = constrain(w, 0.0f, 1.0f);
    s.ambient = (float(a.raw)+w*(float(c.raw)-float(a.raw)))*q;
    s.signal = float(b.raw)*q-s.ambient;
    s.drift = fabs(float(c.raw)-float(a.raw))*q;
    if (s.drift > MAX_AMBIENT_DRIFT) s.quality = AMBIENT_DRIFT;
    else if (s.signal < -2.0f*q) s.quality = NEGATIVE_SIGNAL;
  }
  Serial.print(F("SAMPLE,off1=")); printRaw(a);
  Serial.print(F(",on=")); printRaw(b); Serial.print(F(",off2=")); printRaw(c);
  Serial.print(F(",ambient_lx=")); Serial.print(s.ambient,4);
  Serial.print(F(",signal_lx=")); Serial.print(s.signal,4);
  Serial.print(F(",drift_lx=")); Serial.print(s.drift,4);
  Serial.print(F(",quality=")); Serial.println(qualityLabel(s.quality));
  return s;
}

// Original interaction concept: four score moods, checking, thank-you.
int getMood(float index) {
  if (index < 25.0f) return 0; if (index < 50.0f) return 1;
  if (index < 75.0f) return 2; return 3;
}
void showLights(float index, int mood) {
  int count = constrain(int(ceil(index*NUM_PIXELS/100.0f)),1,int(NUM_PIXELS));
  uint32_t color = mood==0 ? pixels.Color(0,255,0) : mood==1 ? pixels.Color(255,180,0) :
                   mood==2 ? pixels.Color(255,70,0) : pixels.Color(255,0,0);
  for (uint8_t i=0;i<NUM_PIXELS;++i) pixels.setPixelColor(i,i<count ? color : 0);
  pixels.show();
}
void sparkle(int x,int y) {
  display.drawFastHLine(x-3,y,7,SSD1306_WHITE); display.drawFastVLine(x,y-3,7,SSD1306_WHITE);
}
void eye(int x,int y,int h) {
  display.fillRoundRect(x,y,12,h,5,SSD1306_WHITE);
  display.fillCircle(x+4,y+4,2,SSD1306_BLACK);
}
void smile() {
  display.drawLine(51,37,77,37,SSD1306_WHITE);
  display.drawLine(51,37,58,44,SSD1306_WHITE); display.drawLine(58,44,64,46,SSD1306_WHITE);
  display.drawLine(64,46,70,44,SSD1306_WHITE); display.drawLine(70,44,77,37,SSD1306_WHITE);
}
void heart(int x,int y) {
  display.fillCircle(x-4,y,5,SSD1306_WHITE); display.fillCircle(x+4,y,5,SSD1306_WHITE);
  display.fillTriangle(x-9,y,x+9,y,x,y+11,SSD1306_WHITE);
}
void centered(const __FlashStringHelper* text,int x,int y) { display.setCursor(x,y); display.print(text); }
void showFace(float index,int mood,bool calibrationPreview) {
  if (!oledReady) return;
  display.clearDisplay(); display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
  display.setCursor(0,1);
  display.print(calibrationPreview ? F("UI demo: ") : F("Dust: "));
  display.print(int(index+0.5f)); display.print(F("/100"));
  display.drawFastHLine(0,12,128,SSD1306_WHITE);
  switch(mood) {
    case 0:
      display.drawLine(29,30,37,21,SSD1306_WHITE); display.drawLine(37,21,45,30,SSD1306_WHITE);
      display.drawLine(83,30,91,21,SSD1306_WHITE); display.drawLine(91,21,99,30,SSD1306_WHITE);
      smile(); sparkle(17,20); sparkle(111,20); centered(F("So fresh!"),37,55); break;
    case 1:
      eye(32,21,15); eye(84,24,13); display.drawLine(56,40,62,37,SSD1306_WHITE);
      display.drawLine(62,37,69,41,SSD1306_WHITE); display.drawLine(69,41,75,38,SSD1306_WHITE);
      centered(F("?"),108,21); centered(F("A little dusty..."),13,55); break;
    case 2:
      display.drawLine(28,21,46,30,SSD1306_WHITE); display.drawLine(46,30,28,36,SSD1306_WHITE);
      display.drawLine(100,21,82,30,SSD1306_WHITE); display.drawLine(82,30,100,36,SSD1306_WHITE);
      display.drawCircle(64,40,8,SSD1306_WHITE); display.fillCircle(48,45,2,SSD1306_WHITE);
      display.fillCircle(41,48,1,SSD1306_WHITE); centered(F("Achoo!"),46,55); break;
    default:
      display.drawLine(29,24,45,19,SSD1306_WHITE); display.drawLine(83,19,99,24,SSD1306_WHITE);
      eye(32,27,13); eye(84,27,13);
      display.drawLine(53,47,59,41,SSD1306_WHITE); display.drawLine(59,41,69,41,SSD1306_WHITE);
      display.drawLine(69,41,75,47,SSD1306_WHITE);
      display.drawTriangle(108,35,104,44,112,44,SSD1306_WHITE); display.drawCircle(108,44,4,SSD1306_WHITE);
      centered(F("Bath time?"),34,55); break;
  }
  display.display();
}
// One-time greeting: visible during the first normal measurement flash.
// No extra delay, warm-up, calibration stage, or additional LED effect.
void showStartupFace() {
  if (!oledReady) return;
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  centered(F("DUST DIARY"),34,1);
  display.drawFastHLine(0,12,128,SSD1306_WHITE);
  // One open eye and one wink: the ladybird is waking up.
  eye(31,20,16);
  display.drawLine(83,29,90,24,SSD1306_WHITE);
  display.drawLine(90,24,97,29,SSD1306_WHITE);
  smile();
  sparkle(16,23); sparkle(112,20);
  centered(F("Hello, human!"),25,55);
  display.display();
}
void showDetecting() {
  if (!oledReady) return;
  display.clearDisplay(); display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
  centered(F("DUST DIARY"),34,1); display.drawFastHLine(0,12,128,SSD1306_WHITE);
  eye(32,18,14); eye(84,18,14);
  for (int i=0;i<3;++i) display.fillCircle(58+i*6,34,1,SSD1306_WHITE);
  uint8_t completed = roundCount*SAMPLES_PER_ROUND + sampleCount;
  for(uint8_t i=0;i<TOTAL_SAMPLES;++i) {
    int x=7+i*19;
    if(i<completed) display.fillRoundRect(x,40,17,6,1,SSD1306_WHITE);
    else display.drawRoundRect(x,40,17,6,1,SSD1306_WHITE);
  }
  display.setCursor(10,55); display.print(F("Checking dust ")); display.print(completed); display.print(F("/6"));
  display.display();
}
void showDishChangeStatus() {
  if (!oledReady) return;
  display.clearDisplay(); display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
  centered(F("DUST DIARY"),34,1); display.drawFastHLine(0,12,128,SSD1306_WHITE);
  eye(32,22,15); eye(84,22,15); centered(F("Dish change"),31,44); centered(F("Close the lid"),25,55); display.display();
}
void showThanks() {
  if (!oledReady) return;
  display.clearDisplay(); display.setTextSize(1); display.setTextColor(SSD1306_WHITE);
  centered(F("THANK YOU!"),34,2); heart(37,24); heart(91,24); smile(); sparkle(15,20); sparkle(113,20);
  centered(F("Feeling much better"),7,55); display.display();
}

// Blue loading animation runs during sensor waits; sounds remain between measurements.
bool blueActive=false;
unsigned long blueStart=0;
uint8_t lastBlueCount=0;
void startBlue() { if(!blueActive){blueActive=true;blueStart=millis();lastBlueCount=0;} }
void updateBlue() {
  if(!blueActive) return;
  uint8_t count=1+((millis()-blueStart)/BLUE_STEP_MS)%NUM_PIXELS;
  if(count==lastBlueCount) return;
  lastBlueCount=count;
  for(uint8_t i=0;i<NUM_PIXELS;++i) pixels.setPixelColor(i,i<count?pixels.Color(0,0,255):0);
  pixels.show();
}
// Original V7-style 1..8 accumulation, repeated every 150 ms per step.
// Reuse existing waits: no new delay is added to the measurement sequence.
void animatedDelay(unsigned long duration) {
  if (!blueActive) { delay(duration); return; }
  const unsigned long start = millis();
  while (millis() - start < duration) {
    updateBlue();
    delay(1);
  }
  updateBlue();
}
void playCue(int cue) {
  if(!ENABLE_SOUND) return;
  const unsigned int notes[6][2]={{784,1047},{659,587},{523,392},{330,330},{880,880},{523,784}};
  if(cue<0 || cue>5) return;
  tone(BUZZER_PIN,notes[cue][0],60); animatedDelay(70); noTone(BUZZER_PIN); animatedDelay(20);
  tone(BUZZER_PIN,notes[cue][1],60); animatedDelay(70); noTone(BUZZER_PIN);
}
void celebrate() {
  showThanks();
  for(uint8_t i=0;i<NUM_PIXELS;++i) pixels.setPixelColor(i,pixels.Color(0,255,75));
  pixels.show(); playCue(0); delay(600);
}
void waitNextCycle() {
  animatedDelay(CYCLE_INTERVAL);
}
void beginDishChange() {
  clearCapture(); confirmingDish=false;
  if(!changingDish) {
    changingDish=true; startBlue(); updateBlue(); showDishChangeStatus(); playCue(4);
    Serial.println(F("DISH CHANGE: waiting for closed cover"));
  }
}
void acceptSample(float signal) {
  if(resultLocked) {
    Serial.print(F("LOCKED: monitoring only, signal lux: ")); Serial.println(signal,4); return;
  }
  roundSum+=signal; ++sampleCount;
  sessionMin=min(sessionMin,signal); sessionMax=max(sessionMax,signal);
  if(sampleCount==SAMPLES_PER_ROUND) {
    float mean=roundSum/SAMPLES_PER_ROUND;
    roundSignals[roundCount++]=mean; clearPartialRound();
    Serial.print(F("Round mean lux: ")); Serial.println(mean,4);
  }
  showDetecting();
  if(roundCount<ROUND_COUNT) return;
  float total=0.0f, lo=INFINITY, hi=-INFINITY;
  for(uint8_t i=0;i<ROUND_COUNT;++i) {total+=roundSignals[i];lo=min(lo,roundSignals[i]);hi=max(hi,roundSignals[i]);}
  const float sessionMean=total/ROUND_COUNT;
  // Only the FIRST accepted complete six-sample capture sets the baseline.
  const bool firstCalibration=!isfinite(sessionBaseline);
  if(firstCalibration) {
    sessionBaseline=sessionMean;
    Serial.print(F("CLEAN BASELINE SAVED: ")); Serial.println(sessionBaseline,4);
  }
  const float previousIndex=displayedIndex;
  displayedIndex=rawIndex(sessionMean);
  currentMood=getMood(displayedIndex); resultLocked=true; blueActive=false;
  changingDish=false; confirmingDish=false;
  Serial.println(F("THREE ROUNDS COMPLETE: mean index locked"));
  Serial.println(F("LED mode: 3"));
  for(uint8_t i=0;i<ROUND_COUNT;++i) {
    Serial.print(F("Round ")); Serial.print(i+1); Serial.print(F(" mean lux: "));
    Serial.print(roundSignals[i],4); Serial.print(F(" index: ")); Serial.println(rawIndex(roundSignals[i]),2);
  }
  Serial.print(F("Session mean signal lux: ")); Serial.println(sessionMean,4);
  Serial.print(F("Clean baseline lux: ")); Serial.println(sessionBaseline,4);
  Serial.print(F("Relative signal lux: ")); Serial.println(sessionMean-sessionBaseline,4);
  Serial.print(F("Round mean range lux: ")); Serial.println(hi-lo,4);
  Serial.print(F("Observed flash range lux: ")); Serial.println(sessionMax-sessionMin,4);
  Serial.print(F("Final dust index: ")); Serial.print(displayedIndex,1); Serial.println(F("/100"));
  // Celebration is triggered by a measured improvement, never first calibration.
  if(!firstCalibration && isfinite(previousIndex) && previousIndex>=75.0f && displayedIndex<=5.0f) celebrate();
  // Cosmetic startup preview only: never change the measured index or baseline.
  float faceIndex = displayedIndex;
  if (firstCalibration) {
    randomSeed((micros() ^ (unsigned long)(sessionMean * 10000.0f)) | 1UL);
    faceIndex = (float)random(0, 6);  // 0..5 inclusive, once per boot
    Serial.print(F("Startup UI demo (not measured): "));
    Serial.print(faceIndex, 0); Serial.println(F("/100"));
  }
  showLights(displayedIndex,currentMood);
  showFace(faceIndex,currentMood,firstCalibration);
  playCue(currentMood);
}
void readCommands() {
  // R repeats measurement, but does not change the clean baseline.
  while(Serial.available()) {
    char c=char(Serial.read());
    if(c=='R'||c=='r') {
      clearCapture(); changingDish=false; confirmingDish=false;
      startBlue(); updateBlue(); showDetecting(); Serial.println(F("REMEASURE: baseline retained"));
    }
  }
}
void setup() {
  Serial.begin(115200);
  pinMode(LED1,OUTPUT); pinMode(LED2,OUTPUT); setDetectionLEDs(false);
  pinMode(BUZZER_PIN,OUTPUT); digitalWrite(BUZZER_PIN,LOW);
  Wire.begin();
#ifdef WIRE_HAS_TIMEOUT
  Wire.setWireTimeout(25000,true);
#endif
  pixels.begin(); pixels.setBrightness(25); pixels.clear(); pixels.show();
  oledReady=display.begin(SSD1306_SWITCHCAPVCC,OLED_ADDRESS);
  showStartupFace(); startBlue(); updateBlue();
  Serial.println(F("DUST DIARY - Session Baseline"));
  Serial.println(F("First completed capture must use known clean dish."));
  Serial.print(F("Relative full-scale span lux: ")); Serial.println(DUST_SIGNAL_RANGE,3);
  // No special warm-up or calibration stage. Enter normal measurement immediately.
}
void loop() {
  readCommands(); ++cycleNumber;
  Sample s=acquireSample();
  const bool coverOpen=isfinite(s.ambientPeak) &&
    (s.ambientPeak>=LID_OPEN_AMBIENT || (changingDish && s.ambientPeak>LID_CLOSED_AMBIENT));
  if(coverOpen || s.quality==AMBIENT_DRIFT) {
    beginDishChange();
    Serial.println(F("HOLD: lid open or ambient drift"));
  } else if(s.quality!=OK || !isfinite(s.signal)) {
    clearPartialRound(); Serial.print(F("HOLD: ")); Serial.println(qualityLabel(s.quality));
  } else if(changingDish && !confirmingDish) {
    confirmingDish=true; closeTime=millis(); showDetecting();
    Serial.println(F("COVER CLOSED: confirming dish change"));
  } else if(changingDish && millis()-closeTime<DISH_SETTLE_MS) {
    Serial.println(F("HOLD: normal dish settling"));
  } else {
    acceptSample(s.signal);
  }
  waitNextCycle();
}
