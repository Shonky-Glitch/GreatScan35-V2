#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cmath>

namespace Telemetry {
constexpr uint32_t Magic=0x4753544d;
constexpr uint8_t Version=2, Channel=1;
constexpr uint32_t IntervalMs=100, TimeoutMs=2000;
enum Field : uint8_t {
    Speed, Rpm, BoostPsi, Gear, Selector, Coolant, FuelRemaining, Atf,
    Odometer, FuelRate, Load, EgtPre, EgtPost, Dpf, StarterVoltage, StarterSoc,
    AuxVoltage, AuxCurrent, AuxTemp, AuxSoc,
    DriveDistance, DriveSeconds, DriveEconomy, DriveFuel, DriveRange, DriveSpeed,
    TripDistance, TripSeconds, TripEconomy, TripFuel, TripRange, TripSpeed,
    Map, Baro, Maf, Throttle, Intake, ChargeAir, EngineSeconds, ModuleVoltage,
    FuelLevel, Rail, DesiredRail, FuelTemp, Egr, EgrError,
    CommandedGear, ShiftInput, OutputShaft, AtfSensorVoltage, TcmVoltage, TcmHighSpeed,
    StarterCurrent, StarterTemp, OutsideAir, Ambient, DistanceMil, DistanceClear, Steering, Dimmer,
    PcmCoolant, PcmRpm, PcmSpeed, PcmIntake, PcmAmbient, PcmFuelRate, TcmRpm, TcmSpeed, StandardSpeed,
    DrivePeakBoost, DrivePeakPre, DrivePeakPost, DrivePeakCoolant, DrivePeakRail, DriveMovingSeconds,
    TripPeakBoost, TripPeakPre, TripPeakPost, TripPeakCoolant, TripPeakRail, TripMovingSeconds,
    InstantEconomy, Can2State, CenturyState,
    TripBDistance, TripBSeconds, TripBEconomy, TripBFuel, TripBRange, TripBSpeed,
    TripBPeakBoost, TripBPeakPre, TripBPeakPost, TripBPeakCoolant, TripBPeakRail, TripBMovingSeconds,
    PcmHighSpeed, Count
};
// Keep the retired battery's wire IDs stable for existing firmware and saved layouts.
constexpr bool isCenturyField(Field field) {
    return field==AuxVoltage || field==AuxCurrent || field==AuxTemp || field==AuxSoc || field==CenturyState;
}
enum Flag : uint8_t { EngineRunning=1, Can1Traffic=2, Can2Traffic=4, CenturyConnected=8, Dimmed=16, GenericObdMode=32 };
struct Packet {
    uint32_t boot=0, sequence=0;
    uint8_t flags=0;
    uint64_t valid[2]={};
    float values[Count]={};
} __attribute__((packed));
static_assert(Count<=128 && sizeof(float)==4,"Telemetry mask capacity");
inline uint32_t crc32(const void* data,size_t size) {
    auto p=static_cast<const uint8_t*>(data); uint32_t crc=0xffffffff;
    while(size--) { crc^=*p++; for(int b=0;b<8;++b) crc=(crc>>1)^((crc&1)?0xedb88320:0); }
    return ~crc;
}
inline bool has(const Packet& p,Field f) { return f<Count && (p.valid[f/64]&(uint64_t(1)<<(f%64))); }
inline void set(Packet& p,Field f,float value,bool valid=true) {
    if(f>=Count) return;
    const uint64_t mask=uint64_t(1)<<(f%64); p.valid[f/64]&=~mask; p.values[f]=0;
    if(valid && std::isfinite(value)) { p.values[f]=value; p.valid[f/64]|=mask; }
}
inline bool validPayload(const Packet& p) {
    if(p.valid[1]>>(Count-64)) return false;
    for(unsigned i=0;i<Count;++i) if(!std::isfinite(p.values[i])) return false;
    return true;
}
constexpr size_t ChunkBytes=200;
enum Kind : uint8_t { Gauges=1, Diagnostics=2 };
struct Frame {
    uint32_t magic=Magic;
    uint8_t version=Version, kind=Gauges, part=0, parts=0;
    uint32_t boot=0, sequence=0;
    uint16_t totalBytes=0;
    uint8_t bytes[ChunkBytes]={};
    uint32_t checksum=0;
} __attribute__((packed));
static_assert(sizeof(Frame)<=250,"ESP-NOW v1 frame limit");
inline void seal(Frame& f) { f.checksum=crc32(&f,offsetof(Frame,checksum)); }
inline bool decode(const void* bytes,size_t size,Frame& out) {
    if(!bytes || size!=sizeof(Frame)) return false;
    Frame f; std::memcpy(&f,bytes,sizeof(f));
    if(f.magic!=Magic || f.version!=Version || (f.kind!=Gauges && f.kind!=Diagnostics) ||
       !f.parts || f.parts>8 || f.part>=f.parts || !f.totalBytes ||
       (f.totalBytes+ChunkBytes-1)/ChunkBytes!=f.parts ||
       f.checksum!=crc32(&f,offsetof(Frame,checksum))) return false;
    out=f; return true;
}
inline bool newer(uint32_t a,uint32_t b) { const uint32_t d=a-b; return d && d<0x80000000u; }
template<class T> constexpr uint8_t partsFor() { return (sizeof(T)+ChunkBytes-1)/ChunkBytes; }
template<class T> Frame frameFor(const T& p,Kind kind,uint8_t part) {
    Frame f; f.kind=kind; f.part=part; f.parts=partsFor<T>(); f.totalBytes=sizeof(T);
    f.boot=p.boot; f.sequence=p.sequence;
    const size_t offset=part*ChunkBytes;
    if(offset<sizeof(T)) {
        const size_t n=sizeof(T)-offset<ChunkBytes ? sizeof(T)-offset : ChunkBytes;
        std::memcpy(f.bytes,reinterpret_cast<const uint8_t*>(&p)+offset,n);
    }
    seal(f); return f;
}
// Publish only complete snapshots. Missing fragments cannot refresh old readings.
// Bind to one sender for this receiver's lifetime; sequence arithmetic wraps.
template<class T,Kind K> class MessageReceiver {
public:
    bool accept(const uint8_t* mac,const void* bytes,size_t size,uint32_t now) {
        Frame f; if(!mac || !decode(bytes,size,f) || f.kind!=K || f.totalBytes!=sizeof(T)) return false;
        if(bound_ && std::memcmp(mac,mac_,6)) return false;
        if(complete_ && f.boot==packet_.boot && !newer(f.sequence,packet_.sequence)) return false;
        if(mask_ && f.boot==pendingBoot_ && f.sequence!=pendingSequence_ && !newer(f.sequence,pendingSequence_)) return false;
        if(!mask_ || f.boot!=pendingBoot_ || f.sequence!=pendingSequence_ || uint32_t(now-startMs_)>TimeoutMs) {
            pending_=T{}; mask_=0; pendingBoot_=f.boot; pendingSequence_=f.sequence; startMs_=now;
        }
        if(mask_&(1u<<f.part)) return false;
        std::memcpy(mac_,mac,6); bound_=true;
        const size_t offset=f.part*ChunkBytes, n=sizeof(T)-offset<ChunkBytes ? sizeof(T)-offset : ChunkBytes;
        std::memcpy(reinterpret_cast<uint8_t*>(&pending_)+offset,f.bytes,n);
        mask_|=1u<<f.part;
        if(mask_!=((1u<<partsFor<T>())-1)) return false;
        mask_=0;
        if(pending_.boot!=f.boot || pending_.sequence!=f.sequence || !validPayload(pending_)) return false;
        packet_=pending_; receivedMs_=now; complete_=true; return true;
    }
    bool fresh(uint32_t now) const { return complete_ && uint32_t(now-receivedMs_)<=TimeoutMs; }
    const T& packet() const { return packet_; }
    const uint8_t* mac() const { return mac_; }
private:
    T packet_{},pending_{};
    uint8_t mac_[6]={},mask_=0;
    bool bound_=false,complete_=false;
    uint32_t receivedMs_=0,startMs_=0,pendingBoot_=0,pendingSequence_=0;
};
using Receiver=MessageReceiver<Packet,Gauges>;
}
