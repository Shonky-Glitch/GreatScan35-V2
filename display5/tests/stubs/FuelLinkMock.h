#pragma once
#include "display_link.h"
#include <vector>
#include <utility>
extern Telemetry::Packet sample;
namespace TestFuelLink {
inline FuelCalibration::Meter meter;
inline DisplayControl::Response reply;
inline bool pending=false;
inline std::vector<std::pair<DisplayControl::Action,uint16_t>> commands;
inline bool command(DisplayControl::Action action,uint16_t tenths) {
    if(!DisplayControl::fuelAction(action) || !DisplayControl::validSelection(action,tenths&255,tenths>>8)) return false;
    commands.push_back({action,tenths});reply={};reply.boot=sample.boot;reply.action=action;
    reply.module=tenths&255;reply.saved=tenths>>8;reply.accepted=1;
    if(action==DisplayControl::BeginFuelFill) meter.beginFull();
    if(action==DisplayControl::ResetFuel) meter.reset();
    if(action==DisplayControl::ApplyFuel) reply.accepted=meter.apply(float(tenths)/10)==FuelCalibration::Result::Applied;
    DisplayControl::fuelSnapshot(meter.state(),reply);
    std::snprintf(reply.message,sizeof(reply.message),"%s",reply.accepted?"Fuel setting acknowledged":"Fuel setting rejected");
    pending=true;return true;
}
inline bool result(DisplayControl::Response& out) {if(!pending) return false;out=reply;pending=false;return true;}
}
