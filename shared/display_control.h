#pragma once
#include <cstdio>
#include "telemetry_protocol.h"
#include "../src/core/dtc_baseline.h"
#include "../src/core/obd_dtc.h"
#include "../src/core/vehicle_mode.h"
#include "../src/core/obd_vin.h"
#include "../src/core/fuel_calibration.h"

namespace DisplayControl {
constexpr uint32_t Magic=0x47534354;
enum Action : uint8_t { Query=1, StartScan=2, ResetTrip=3, ResetTripB=4, QueryObd=5, StartObdScan=6, CancelScan=7, SetVehicleMode=8, StartVin=9, QueryVin=10,
    QueryFuel=11,BeginFuelFill=12,ApplyFuel=13,ResetFuel=14 };
inline bool fuelAction(uint8_t action) {return action>=QueryFuel && action<=ResetFuel;}
inline bool validSelection(uint8_t action,uint8_t module,uint8_t saved) {
    // New fuel commands reuse the two existing selection bytes as pump litres
    // in tenths. All original request/response sizes and action IDs stay fixed.
    if(action==ApplyFuel) {const unsigned tenths=module|(unsigned(saved)<<8);return tenths>=50 && tenths<=2000;}
    if(fuelAction(action)) return module==0 && saved==0;
    if(action<Query || action>QueryVin || saved>1) return false;
    if(action==StartVin || action==QueryVin) return module==0 && saved==0;
    if(action==SetVehicleMode) return VehicleProfile::valid(module) && saved==0;
    if(action==QueryObd) return module<ObdDtc::EcuCount*ObdDtc::ModeCount && saved==0;
    if(action==StartObdScan || action==CancelScan) return module==0 && saved==0;
    return module<FordPx2Profile::ModuleCount;
}
struct Request {
    uint32_t magic=Magic, targetBoot=0, clientBoot=0, id=0;
    uint8_t version=1, action=Query, module=0, saved=0;
    uint32_t checksum=0;
} __attribute__((packed));
inline void seal(Request& r) { r.checksum=Telemetry::crc32(&r,offsetof(Request,checksum)); }
inline bool decode(const void* data,size_t size,Request& out) {
    if(!data || size!=sizeof(Request)) return false;
    Request r; std::memcpy(&r,data,sizeof(r));
    if(r.magic!=Magic || r.version!=1 || !validSelection(r.action,r.module,r.saved) || !r.id ||
       r.checksum!=Telemetry::crc32(&r,offsetof(Request,checksum))) return false;
    out=r; return true;
}
struct Module {
    uint8_t state=0,error=0,nrc=0,truncated=0;
    uint16_t count=0;
} __attribute__((packed));
struct Context {
    char sessionId[33]={};
    int64_t epochSeconds=0;
    uint32_t startedMs=0;
    float rpm=0,odometerKm=0;
    uint8_t rpmAvailable=0,odometerAvailable=0,canStarted[2]={};
    uint32_t canLastRxMs[2]={},canTxErrors[2]={},canTimeouts[2]={};
} __attribute__((packed));
inline Context contextFrom(const DtcScanContext& c) {
    Context out;
    memcpy(out.sessionId,c.sessionId,sizeof(out.sessionId));
    out.epochSeconds=c.epochSeconds;out.startedMs=c.startedMs;out.rpm=c.rpm;out.odometerKm=c.odometerKm;
    out.rpmAvailable=c.rpmAvailable;out.odometerAvailable=c.odometerAvailable;
    for(unsigned i=0;i<2;++i) {
        out.canStarted[i]=c.canStarted[i];out.canLastRxMs[i]=c.canLastRxMs[i];
        out.canTxErrors[i]=c.canTxErrors[i];out.canTimeouts[i]=c.canTimeouts[i];
    }
    return out;
}
struct Response {
    uint32_t boot=0,sequence=0,clientBoot=0,requestId=0;
    uint8_t action=Query,accepted=0,available=0,saved=0,module=0,phase=0,completed=0,current=0;
    Module modules[FordPx2Profile::ModuleCount]={};
    Context context{};
    uint32_t completedMs=0;
    uint16_t rawLength=0;
    uint8_t raw[DtcProtocol::kMaxRawResponse]={};
    char message[96]={};
} __attribute__((packed));
static_assert(sizeof(Context)==81 && sizeof(Response)==547,"Diagnostic wire layout changed");
// One selected ECU/category payload plus all eight ECU summaries for that category.
// Selection = ECU index * 3 + category index (stored, pending, permanent).
inline bool obdSnapshot(const ObdDtc::Reader& reader,const Context& context,uint8_t selection,Response& out) {
    if(!validSelection(QueryObd,selection,0)) return false;
    out.action=QueryObd;out.module=selection;out.saved=0;out.accepted=1;out.available=reader.hasScan();
    out.context=context;
    out.phase=reader.active()?1:reader.cancelled()?3:reader.hasScan()?2:0;
    out.completed=reader.completedModes();out.current=reader.active()?reader.completedModes():0;
    const size_t ecu=selection/ObdDtc::ModeCount,mode=selection%ObdDtc::ModeCount;
    for(size_t i=0;i<FordPx2Profile::ModuleCount;++i) out.modules[i]={};
    for(size_t i=0;i<ObdDtc::EcuCount;++i) {
        const auto& result=reader.report(i,mode);
        out.modules[i].state=static_cast<uint8_t>(result.state);
        out.modules[i].nrc=result.nrc;out.modules[i].count=result.count;
        out.modules[i].truncated=result.state==ObdDtc::State::Overflow;
    }
    const auto& result=reader.report(ecu,mode);
    out.completedMs=result.completedMs;out.rawLength=result.rawLength;
    std::memset(out.raw,0,sizeof(out.raw));std::memcpy(out.raw,result.raw,out.rawLength);
    return true;
}
inline void vinSnapshot(const ObdVin::Reader& reader,Response& out) {
    out.action=QueryVin;out.accepted=1;out.available=reader.state()==ObdVin::State::Available;
    out.modules[0].state=static_cast<uint8_t>(reader.state());
    out.context.startedMs=reader.startedMs();
    out.rawLength=out.available?17:0;
    if(out.available) std::memcpy(out.raw,reader.vin(),17);
    std::snprintf(out.message,sizeof(out.message),"%s",ObdVin::stateName(reader.state()));
}
inline void fuelSnapshot(const FuelCalibration::State& state,Response& out) {
    out.available=1;out.rawLength=sizeof(state);std::memcpy(out.raw,&state,sizeof(state));
}
inline bool fuelState(const Response& response,FuelCalibration::State& state) {
    if(!fuelAction(response.action) || response.available!=1 || response.rawLength!=sizeof(state)) return false;
    std::memcpy(&state,response.raw,sizeof(state));return FuelCalibration::valid(state);
}
inline bool validPayload(const Response& r) {
    if(!validSelection(r.action,r.module,r.saved) || r.rawLength>sizeof(r.raw) || r.available>1 ||
       r.accepted>1 || r.context.sessionId[32] || r.message[95]) return false;
    if(fuelAction(r.action)) {
        FuelCalibration::State state;
        if(!fuelState(r,state) || r.phase || r.completed || r.current) return false;
    } else if(r.action==QueryVin) {
        if(r.phase || r.completed || r.current || r.modules[0].state>uint8_t(ObdVin::State::Cancelled)) return false;
        const bool available=r.modules[0].state==uint8_t(ObdVin::State::Available);
        if(bool(r.available)!=available || (available? !ObdVin::valid(r.raw,r.rawLength):r.rawLength!=0)) return false;
    } else if(r.action==QueryObd) {
        if(r.phase>3 || r.completed>ObdDtc::ModeCount || r.current>=ObdDtc::ModeCount) return false;
        for(const auto& m:r.modules) if(m.state>uint8_t(ObdDtc::State::Cancelled) || m.error || m.count>ObdDtc::MaxCodes || m.truncated>1) return false;
    } else {
        if(r.action==SetVehicleMode && !VehicleProfile::valid(r.current)) return false;
        if(r.phase>2 || r.completed>FordPx2Profile::ModuleCount || r.current>=FordPx2Profile::ModuleCount) return false;
        for(const auto& m:r.modules) if(m.state>5 || m.error>8 || m.truncated>1) return false;
    }
    return std::isfinite(r.context.rpm) && std::isfinite(r.context.odometerKm);
}
using Receiver=Telemetry::MessageReceiver<Response,Telemetry::Diagnostics>;
// Requests are stop-and-wait. Retries of the latest request return its cached
// result; stale IDs are rejected. A client reboot is a new request namespace.
class RequestGate {
public:
    enum Result { New, Duplicate, Reject };
    Result inspect(const uint8_t* mac,const Request& r,uint32_t targetBoot) const {
        if(!mac || r.targetBoot!=targetBoot || (bound_ && std::memcmp(mac,mac_,6))) return Reject;
        if(bound_ && r.clientBoot==clientBoot_) {
            if(r.id==id_) return std::memcmp(&r,&last_,sizeof(r))==0 ? Duplicate : Reject;
            if(!Telemetry::newer(r.id,id_)) return Reject;
        }
        return New;
    }
    void commit(const uint8_t* mac,const Request& r) {
        std::memcpy(mac_,mac,6); bound_=true; clientBoot_=r.clientBoot; id_=r.id; last_=r;
    }
private:
    bool bound_=false;
    uint8_t mac_[6]={};
    uint32_t clientBoot_=0,id_=0;
    Request last_{};
};
}
