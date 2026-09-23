#pragma once
#include "../../shared/telemetry_protocol.h"
#include "../../shared/display_control.h"
namespace EspNowTelemetry {
bool begin(bool phoneDashboard);
void send(Telemetry::Packet packet);
using ControlHandler = void (*)(const DisplayControl::Request&, DisplayControl::Response&);
void tickControl(ControlHandler handler);
}
