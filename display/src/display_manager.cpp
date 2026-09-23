#include "display_manager.h"

#include <Arduino.h>
#include <Wire.h>

#include "board_config.h"

namespace {

bool tcaWrite(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(Board::TCA9554_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool tcaRead(uint8_t reg, uint8_t& value) {
  Wire.beginTransmission(Board::TCA9554_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(static_cast<uint8_t>(Board::TCA9554_ADDR),
                       static_cast<uint8_t>(1)) != 1) {
    return false;
  }
  value = Wire.read();
  return true;
}

void resetDisplay() {
  constexpr uint8_t OUT = 0x01;
  constexpr uint8_t CFG = 0x03;
  uint8_t value = 0;
  tcaWrite(CFG, 0xFF);
  if (tcaRead(CFG, value)) {
    tcaWrite(CFG, value & ~Board::TCA9554_RESET_MASK);
  }
  if (tcaRead(OUT, value)) {
    tcaWrite(OUT, value | Board::TCA9554_RESET_MASK);
    delay(10);
    tcaWrite(OUT, value & ~Board::TCA9554_RESET_MASK);
    delay(10);
    tcaWrite(OUT, value | Board::TCA9554_RESET_MASK);
  }
  delay(200);
}

}  // namespace

void DisplayManager::begin() {
  pinMode(Board::LCD_BL, OUTPUT);
  digitalWrite(Board::LCD_BL, LOW);
  delay(80);
  resetDisplay();
  tft_.init();
  tft_.setRotation(3);
  digitalWrite(Board::LCD_BL, HIGH);
  delay(80);
  tft_.fillScreen(TFT_BLACK);
}

TFT_eSPI& DisplayManager::graphics() {
  return tft_;
}
