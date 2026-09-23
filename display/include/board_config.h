#pragma once
#include <Arduino.h>
namespace Board {
constexpr int LCD_BL=6;
constexpr int TOUCH_SDA=8,TOUCH_SCL=7;
constexpr uint8_t TOUCH_ADDR=0x38;
constexpr uint8_t TCA9554_ADDR=0x20,TCA9554_RESET_MASK=0x03;
constexpr int SCREEN_W=480,SCREEN_H=320;
constexpr uint16_t RAW_X_MIN=25,RAW_X_MAX=312,RAW_Y_MIN=25,RAW_Y_MAX=479;
constexpr int SD_CLK=11,SD_CMD=10,SD_D0=9;
}
