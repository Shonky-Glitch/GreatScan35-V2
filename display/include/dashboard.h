#pragma once
#include <TFT_eSPI.h>
#include "../../shared/telemetry_protocol.h"
namespace Dashboard {
void begin(TFT_eSPI& graphics);
void touch(int x,int y,bool pressed);
void tick(const Telemetry::Packet& packet,bool live);
uint8_t page();
uint8_t renderMode();
}
