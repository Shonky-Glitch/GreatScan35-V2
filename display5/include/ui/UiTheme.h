#pragma once
#include <stdint.h>
namespace UiTheme {
struct Palette { uint16_t background,primaryText,secondaryText,active,success,warning,error,border,card; };
extern Palette Dark;
bool setNight(bool);
bool isNight();
uint16_t reading(uint16_t color);
namespace Readings {
constexpr uint16_t Motion=0x3E9F, Temperature=0xFD0E, Fuel=0x87EE;
constexpr uint16_t Electrical=0x651F, Trip=0xC4FF, Pressure=0xFE68;
}
}
