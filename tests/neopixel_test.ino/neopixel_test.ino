/*
 * Dust Diary - NeoPixel Test
 * CASA0016 - Connected Sensor Systems
 *
 * Hardware:
 * Arduino UNO R3
 * NeoPixel DIN -> D6
 * 8 NeoPixels
 */

#include <Adafruit_NeoPixel.h>

const int NEOPIXEL_PIN = 6;
const int NUM_PIXELS = 8;
const int BRIGHTNESS = 25;

Adafruit_NeoPixel pixels(
  NUM_PIXELS,
  NEOPIXEL_PIN,
  NEO_GRB + NEO_KHZ800
);

// Display a specified colour and number of pixels
void showColour(uint32_t colour, int count) {

  pixels.clear();

  count = constrain(count, 0, NUM_PIXELS);

  for (int i = 0; i < count; i++) {
    pixels.setPixelColor(i, colour);
  }

  pixels.show();
}

// Test each pixel individually
void testIndividualPixels() {

  Serial.println("Individual pixel test");

  for (int i = 0; i < NUM_PIXELS; i++) {

    pixels.clear();

    pixels.setPixelColor(
      i,
      pixels.Color(0, 100, 255)
    );

    pixels.show();

    Serial.print("Pixel: ");
    Serial.println(i + 1);

    delay(300);
  }

  pixels.clear();
  pixels.show();
}

// Startup animation from Dust Diary V1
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

void setup() {

  Serial.begin(9600);

  pixels.begin();
  pixels.setBrightness(BRIGHTNESS);

  pixels.clear();
  pixels.show();

  Serial.println("Dust Diary - NeoPixel Test");

  startupAnimation();
}

void loop() {

  testIndividualPixels();

  // Green
  Serial.println("Green");
  showColour(pixels.Color(0, 255, 0), NUM_PIXELS);
  delay(1000);

  // Yellow
  Serial.println("Yellow");
  showColour(pixels.Color(255, 180, 0), NUM_PIXELS);
  delay(1000);

  // Orange
  Serial.println("Orange");
  showColour(pixels.Color(255, 70, 0), NUM_PIXELS);
  delay(1000);

  // Red
  Serial.println("Red");
  showColour(pixels.Color(255, 0, 0), NUM_PIXELS);
  delay(1000);

  // Blue
  Serial.println("Blue");
  showColour(pixels.Color(0, 100, 255), NUM_PIXELS);
  delay(1000);

  // Test Dust Diary feedback levels
  Serial.println("Dust level feedback test");

  showColour(pixels.Color(0, 255, 0), 1);
  delay(1500);

  showColour(pixels.Color(255, 180, 0), 3);
  delay(1500);

  showColour(pixels.Color(255, 70, 0), 5);
  delay(1500);

  showColour(pixels.Color(255, 0, 0), 8);
  delay(1500);

  pixels.clear();
  pixels.show();

  delay(1000);
}