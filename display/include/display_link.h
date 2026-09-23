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
bool result(DisplayControl::Response& response);
String message();
}
