#pragma once
#include <stdint.h>
namespace UiTheme {
struct Palette { uint16_t background,primaryText,secondaryText,active,success,warning,error,border,card; };
extern const Palette Dark;
}
