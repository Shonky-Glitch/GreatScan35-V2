#pragma once
#include "dtc_graphics.h"
#include "../../shared/telemetry_protocol.h"
namespace ObdUi {
void enter();
void touch(int x,int y);
void scroll(int dy);
void tick(DtcGraphics& graphics,const Telemetry::Packet& packet,bool live,bool force);
}
