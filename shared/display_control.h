#pragma once
#include "telemetry_protocol.h"
#include "../src/core/dtc_baseline.h"

namespace DisplayControl {
constexpr uint32_t Magic=0x47534354;
enum Action : uint8_t { Query=1, StartScan=2, ResetTrip=3, ResetTripB=4 };
struct Request {
    uint32_t magic=Magic, targetBoot=0, clientBoot=0, id=0;
    uint8_t version=1, action=Query, module=0, saved=0;
    uint32_t checksum=0;
} __attribute__((packed));
inline void seal(Request& r) { r.checksum=Telemetry::crc32(&r,offsetof(Request,checksum)); }
inline bool decode(const void* data,size_t size,Request& out) {
    if(!data || size!=sizeof(Request)) return false;
    Request r; std::memcpy(&r,data,sizeof(r));
    if(r.magic!=Magic || r.version!=1 || r.action<Query || r.action>ResetTripB ||
       r.module>=FordPx2Profile::ModuleCount || r.saved>1 || !r.id ||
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
inline bool validPayload(const Response& r) {
    if(r.module>=FordPx2Profile::ModuleCount || r.phase>2 || r.completed>FordPx2Profile::ModuleCount ||
       r.current>=FordPx2Profile::ModuleCount || r.rawLength>sizeof(r.raw) || r.saved>1 || r.available>1 ||
       r.action<Query || r.action>ResetTripB || r.context.sessionId[32] || r.message[95]) return false;
    for(const auto& m:r.modules) if(m.state>5 || m.error>5) return false;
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
