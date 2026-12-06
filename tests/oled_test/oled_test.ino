#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_NeoPixel.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  -1
);

Adafruit_NeoPixel pixels(
  8, 6, NEO_GRB + NEO_KHZ800
);

void setup() {

  Serial.begin(9600);

  // Disable detection LED
  pinMode(4, OUTPUT);
  digitalWrite(4, LOW);

  // Disable NeoPixels
  pixels.begin();
  pixels.clear();
  pixels.show();

  // Initialise OLED
  if (!display.begin(
        SSD1306_SWITCHCAPVCC, 0x3C)) {

    Serial.println("OLED failed");
    while (true);
  }

  Serial.println("OLED initialised");

  display.clearDisplay();

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(34, 5);
  display.println("Dust Diary");

  // Left eye
  display.fillRoundRect(
    30, 22, 14, 19, 6, SSD1306_WHITE
  );

  // Right eye
  display.fillRoundRect(
    84, 22, 14, 19, 6, SSD1306_WHITE
  );

  // Smile
  display.drawLine(51, 45, 57, 51, SSD1306_WHITE);
  display.drawLine(57, 51, 70, 51, SSD1306_WHITE);
  display.drawLine(70, 51, 76, 45, SSD1306_WHITE);

  display.display();
}

void loop() {
}