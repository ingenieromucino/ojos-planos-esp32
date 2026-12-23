#include <Arduino.h>
#include "board.h"

static Display lcd;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);
  lcd.init();
  lcd.setRotation(1);
  lcd.fillScreen(0x2D4F);
  lcd.fillCircle(100, 120, 45, TFT_WHITE);
  lcd.fillCircle(220, 120, 45, TFT_WHITE);
  lcd.setBrightness(200);
}

void loop() { delay(100); }
