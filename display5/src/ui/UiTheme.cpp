#include "ui/UiTheme.h"
namespace {
constexpr UiTheme::Palette Day={0x0862,0xEF7D,0x94D4,0x04DD,0x4EAD,0xFD66,0xF269,0x31C8,0x1925};
constexpr UiTheme::Palette Night={0x0000,0x9CD3,0x6B4D,0x02F2,0x2B86,0x9B83,0xA924,0x18C3,0x0841};
bool night=false;
}
UiTheme::Palette UiTheme::Dark=Day;
bool UiTheme::setNight(bool value) {if(value==night) return false;night=value;Dark=night?Night:Day;return true;}
bool UiTheme::isNight() {return night;}
uint16_t UiTheme::reading(uint16_t color) {
    if(!night) return color;
    return (((((color>>11)&31)*3/5)<<11)|((((color>>5)&63)*3/5)<<5)|((color&31)*3/5));
}
