#pragma once
#include <Arduino.h>
#include "../../shared/display_control.h"
namespace DisplayLink {
void begin();
void tick();
bool snapshot(Telemetry::Packet& packet);
bool ready();
bool busy();
bool request(DisplayControl::Action action,uint8_t module=0,bool saved=false);
bool fuelCommand(DisplayControl::Action action,uint16_t tenthsLitres=0);
bool result(DisplayControl::Response& response);
String message();
String vinText();
}
