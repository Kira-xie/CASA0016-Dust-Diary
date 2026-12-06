/*
 * Dust Diary - LDR Test
 * CASA0016 - Connected Sensor Systems
 *
 * Hardware:
 * Arduino UNO R3
 * LDR voltage divider -> A0
 * White LED           -> D4
 *
 * LED OFF: Ambient light
 * LED ON:  Ambient light + active illumination
 *
 * Signal = LED ON - LED OFF
 */

const int LDR_PIN = A0;
const int LED_PIN = 4;

const int SAMPLE_COUNT = 20;

const unsigned long SETTLE_TIME = 3000;
const unsigned long DISPLAY_TIME = 3000;

// Average LDR readings from Dust Diary V1/V2
float readLight() {

  long total = 0;

  for (int i = 0; i < SAMPLE_COUNT; i++) {

    total += analogRead(LDR_PIN);

    delay(5);
  }

  return total / (float)SAMPLE_COUNT;
}

// Measure the active optical signal
float measureLight(
  float &offValue,
  float &onValue
) {

  // Measure ambient light
  digitalWrite(LED_PIN, LOW);

  delay(SETTLE_TIME);

  offValue = readLight();

  // Measure active illumination
  digitalWrite(LED_PIN, HIGH);

  delay(SETTLE_TIME);

  onValue = readLight();

  // Turn off the detection LED
  digitalWrite(LED_PIN, LOW);

  // Remove ambient light contribution
  return onValue - offValue;
}

void setup() {

  Serial.begin(9600);

  pinMode(LDR_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);

  digitalWrite(LED_PIN, LOW);

  Serial.println("==========================");
  Serial.println("Dust Diary - LDR Test");
  Serial.println("==========================");

  Serial.println("LDR Pin: A0");
  Serial.println("White LED Pin: D4");
  Serial.println("Sample Count: 20");
  Serial.println("ADC Range: 0 - 1023");
  Serial.println("==========================");
}

void loop() {

  float offValue = 0.0;
  float onValue = 0.0;

  float signal = measureLight(
    offValue,
    onValue
  );

  Serial.print("OFF: ");
  Serial.print(offValue, 2);

  Serial.print(" | ON: ");
  Serial.print(onValue, 2);

  Serial.print(" | Signal: ");
  Serial.print(signal, 2);

  // Check ADC limits
  if (offValue >= 1015 ||
      onValue >= 1015) {

    Serial.print(" | ADC NEAR UPPER LIMIT");

  } else if (offValue <= 8 ||
             onValue <= 8) {

    Serial.print(" | ADC NEAR LOWER LIMIT");

  } else {

    Serial.print(" | OK");
  }

  Serial.println();

  delay(DISPLAY_TIME);
}