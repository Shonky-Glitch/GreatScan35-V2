#pragma once
#include <stdint.h>

// Source: waveshareteam/ESP32-S3-Touch-LCD-5 commit
// a7b179dbfccea8121c88770d8a3c53e5a84b1024, BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_5_B.h.
// Expander indices are NOT ESP32 GPIO numbers.
namespace BoardConfig {
constexpr int Width = 1024, Height = 600;
constexpr uint8_t Rotation = 0; // Flipped 180 degrees from rotation 2; touch follows.
constexpr uint32_t RequiredPsramBytes = 8 * 1024 * 1024;
constexpr int DataPins[] = {14,38,18,17,10,39,0,45,48,47,21,1,2,42,41,40};
constexpr int Hsync = 46, Vsync = 3, De = 5, Pclk = 7, Disp = -1;
constexpr uint32_t PixelClockHz = 21000000;
constexpr int Hpw = 24, Hbp = 160, Hfp = 160;
constexpr int Vpw = 2, Vbp = 23, Vfp = 12;
constexpr bool PclkActiveNegative = true;
constexpr int DataWidth = 16, BitsPerPixel = 16, BounceLines = 10;
constexpr int DmaAlignment = 64;
constexpr int Sda = 8, Scl = 9, TouchInterrupt = 4;
constexpr uint32_t I2cHz = 400000;
constexpr uint16_t I2cTimeoutMs = 20;
constexpr uint8_t TouchAddress = 0x5D;
constexpr uint8_t ExpanderSetAddress = 0x24, ExpanderOutputAddress = 0x38;
constexpr uint8_t TouchReset = 1, Backlight = 2, LcdReset = 3, SdCs = 4, UsbSelect = 5;
constexpr uint8_t ExpanderInitialOutputs = 0xFF & ~(1 << Backlight) & ~(1 << UsbSelect);
constexpr uint16_t LcdResetLowMs = 10, LcdResetHighMs = 100;
constexpr uint16_t TouchIntLowMs = 10, TouchResetLowMs = 100, TouchResetHighMs = 200;
constexpr bool TouchSwapXY = false, TouchInvertX = false, TouchInvertY = false;
constexpr bool BacklightPwmSupported = false;
constexpr int BacklightGpio = -1; // CH422G IO2 only; no ESP32 PWM connection.
constexpr int SdMosi = 11, SdClock = 12, SdMiso = 13; // Inventory only; no SD driver.
constexpr uint32_t SerialBaud = 115200;
}
