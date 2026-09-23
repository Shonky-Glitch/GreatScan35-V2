#pragma once
#include <TFT_eSPI.h>
#include "../../shared/telemetry_protocol.h"
namespace DtcUi {
void enter();
void touch(int x,int y);
void scroll(int dy);
void tick(TFT_eSPI& tft,const Telemetry::Packet& packet,bool live,bool force);
}
