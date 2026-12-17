#pragma once
#include "../../../shared/telemetry_protocol.h"
#include <cstdint>
#include <cmath>
#include <cstring>

namespace DashboardFeatures {
using namespace Telemetry;
enum class NightMode : uint8_t { Auto, Day, Night };
// Slot 3 remains reserved to preserve existing NVS thresholds and warning bits.
enum Warning : uint8_t { HotCoolant, HotTransmission, LowFuel, ReservedWarning, LowStarter, WarningCount };
constexpr Warning ActiveWarnings[]={HotCoolant,HotTransmission,LowFuel,LowStarter};
constexpr uint8_t ActiveWarningMask=0x17;
struct Settings {
    uint8_t drive[9]={Speed,Rpm,BoostPsi,Coolant,Atf,Gear,FuelRemaining,EgtPre,Dpf};
    NightMode night=NightMode::Auto;
    uint8_t warnings=ActiveWarningMask;
    float limits[WarningCount]={105,120,10,20,12.0f};
};
constexpr Field WarningFields[WarningCount]={Coolant,Atf,FuelRemaining,Count,StarterVoltage};
constexpr const char* WarningNames[WarningCount]={"HIGH COOLANT","HIGH TRANSMISSION","LOW FUEL","","LOW STARTER VOLTAGE"};
constexpr const char* WarningUnits[WarningCount]={"C","C","L","","V"};
constexpr float LimitMin[WarningCount]={80,80,1,5,9};
constexpr float LimitMax[WarningCount]={140,160,50,80,14.5f};
constexpr float LimitStep[WarningCount]={1,1,1,5,0.1f};
inline bool validStored(const Settings& settings) {
    bool seen[Count]{};
    for(uint8_t field:settings.drive) {if(field>=Count || seen[field]) return false;seen[field]=true;}
    if(uint8_t(settings.night)>2 || (settings.warnings&~0x1f)) return false;
    for(int i=0;i<WarningCount;++i)
        if(!std::isfinite(settings.limits[i]) || settings.limits[i]<LimitMin[i] || settings.limits[i]>LimitMax[i]) return false;
    return true;
}
inline bool valid(const Settings& settings) {
    if(!validStored(settings) || (settings.warnings&~ActiveWarningMask)) return false;
    for(uint8_t field:settings.drive) if(isCenturyField(Field(field))) return false;
    return true;
}
inline bool metricValid(const Packet& packet,Field field,bool live) {
    return live && has(packet,field) && std::isfinite(packet.values[field]);
}
class WarningMonitor {
    struct State {bool active=false,pending=false;uint32_t since=0;};
    State states_[WarningCount]{};
    uint32_t boot_=0;
    bool seen_=false;
public:
    void reset() {for(auto& state:states_) state={};seen_=false;}
    void update(const Packet& packet,bool live,const Settings& settings,uint32_t now) {
        if(!live || (packet.flags&GenericObdMode)) {reset();return;}
        if(seen_ && boot_!=packet.boot) reset();
        seen_=true;boot_=packet.boot;
        constexpr float hysteresis[WarningCount]={2,2,1,3,0.2f};
        for(int i=0;i<WarningCount;++i) {
            auto& state=states_[i];const Field field=WarningFields[i];
            if(!(ActiveWarningMask&settings.warnings&(1u<<i)) || !metricValid(packet,field,live)) {state={};continue;}
            const float value=packet.values[field],limit=settings.limits[i];
            const bool high=i<=HotTransmission;
            const bool trigger=high?value>=limit:value<limit;
            const bool clear=high?value<limit-hysteresis[i]:value>=limit+hysteresis[i];
            const bool waiting=state.active?clear:trigger;
            if(!waiting) state.pending=false;
            else if(!state.pending) {state.pending=true;state.since=now;}
            else if(uint32_t(now-state.since)>=(state.active?5000u:3000u)) {state.active=!state.active;state.pending=false;}
        }
    }
    uint8_t mask() const {uint8_t value=0;for(int i=0;i<WarningCount;++i) if(states_[i].active) value|=1u<<i;return value;}
};

struct DialSettings {float boostOrange=18,boostRed=21;};
inline bool valid(const DialSettings& s) {
    return std::isfinite(s.boostOrange) && std::isfinite(s.boostRed) &&
        s.boostOrange>=1 && s.boostRed<=60 && s.boostRed>=s.boostOrange+1;
}
inline bool validStored(const DialSettings& s) {return valid(s);}
struct WarningEvent {
    uint32_t id=0,readerBoot=0,screenMs=0;
    float value=0,limit=0,odometer=0;
    uint8_t warning=0,odometerValid=0;
};
struct WarningRecords {
    uint32_t nextId=1;
    uint8_t count=0;
    WarningEvent events[10]{};
};
inline bool valid(const WarningRecords& records) {
    if(!records.nextId || records.count>10) return false;
    for(unsigned i=0;i<records.count;++i) {
        const auto& e=records.events[i];
        if(!e.id || e.warning>=WarningCount || !(ActiveWarningMask&(1u<<e.warning)) ||
           !std::isfinite(e.value) || !std::isfinite(e.limit) || !std::isfinite(e.odometer) ||
           e.odometer<0 || e.odometerValid>1 || e.limit<LimitMin[e.warning] || e.limit>LimitMax[e.warning]) return false;
    }
    return true;
}
inline bool validStored(const WarningRecords& records) {return valid(records);}
class WarningHistory {
    uint8_t previous_=0;
    uint32_t boot_=0;
    bool seen_=false;
public:
    WarningRecords records;
    void clear() {records=WarningRecords{};}
    bool observe(const Packet& packet,bool live,uint8_t mask,const Settings& settings,uint32_t now) {
        if(!live || (packet.flags&GenericObdMode)) {previous_=0;return false;}
        if(!seen_ || packet.boot!=boot_) previous_=0;
        seen_=true;boot_=packet.boot;
        const uint8_t raised=mask&ActiveWarningMask&~previous_;previous_=mask;
        bool changed=false;
        for(const auto warning:ActiveWarnings) if((raised&(1u<<warning)) && metricValid(packet,WarningFields[warning],true)) {
            for(int i=9;i>0;--i) records.events[i]=records.events[i-1];
            if(records.count<10) ++records.count;
            auto& e=records.events[0];e={};e.id=records.nextId++;if(!records.nextId) records.nextId=1;
            e.readerBoot=packet.boot;e.screenMs=now;e.warning=warning;
            e.value=packet.values[WarningFields[warning]];e.limit=settings.limits[warning];
            e.odometerValid=metricValid(packet,Odometer,true) && packet.values[Odometer]>=0;
            e.odometer=e.odometerValid?packet.values[Odometer]:0;changed=true;
        }
        return changed;
    }
};

enum class EventState : uint8_t { Falling=1, Stopped=2, SignalLost=3, Restarted=4 };
struct DpfEvent {
    uint32_t id=0,durationMs=0;
    float startSoot=0,endSoot=0,startOdometer=0;
    EventState state=EventState::Stopped;
    bool odometerValid=false;
};
struct DpfRecords {
    uint32_t nextId=1;
    uint8_t count=0;
    DpfEvent events[8]{};
};
inline bool valid(const DpfRecords& records) {
    if(records.count>8 || !records.nextId) return false;
    for(unsigned i=0;i<records.count;++i) {
        const auto& event=records.events[i];
        if(!event.id || uint8_t(event.state)<1 || uint8_t(event.state)>4 ||
           !std::isfinite(event.startSoot) || !std::isfinite(event.endSoot) ||
           event.startSoot<0 || event.startSoot>255 || event.endSoot<0 || event.endSoot>255 ||
           !std::isfinite(event.startOdometer) || event.startOdometer<0) return false;
    }
    return true;
}
inline bool validStored(const DpfRecords& records) {return valid(records);}
class DpfHistory {
    bool seen_=false,falling_=false;
    uint32_t boot_=0,started_=0,lastDrop_=0,lastSave_=0;
    float previous_=0;
    bool finish(EventState state) {
        if(!falling_) return false;
        records.events[0].state=state;falling_=false;return true;
    }
public:
    static constexpr uint32_t HoldMs=120000;
    DpfRecords records;
    bool recover() {
        if(records.count && records.events[0].state==EventState::Falling) {records.events[0].state=EventState::Restarted;return true;}
        return false;
    }
    bool falling() const {return falling_;}
    void clear() {records=DpfRecords{};seen_=falling_=false;}
    bool update(const Packet& packet,bool live,uint32_t now,uint32_t holdMs=HoldMs) {
        const float soot=packet.values[Dpf];
        if(!metricValid(packet,Dpf,live) || (packet.flags&GenericObdMode) || soot<0 || soot>255) {
            seen_=false;return finish(EventState::SignalLost);
        }
        bool changed=false;
        if(seen_ && boot_!=packet.boot) {changed=finish(EventState::Restarted);seen_=false;}
        if(seen_ && soot<previous_) {
            if(!falling_) {
                for(unsigned i=7;i>0;--i) records.events[i]=records.events[i-1];
                if(records.count<8) ++records.count;
                auto& event=records.events[0];event={};event.id=records.nextId++;
                if(!records.nextId) records.nextId=1;
                event.startSoot=previous_;event.state=EventState::Falling;
                event.odometerValid=metricValid(packet,Odometer,live) && packet.values[Odometer]>=0;
                event.startOdometer=event.odometerValid?packet.values[Odometer]:0;
                started_=now;falling_=true;lastSave_=now;changed=true;
            }
            auto& event=records.events[0];event.endSoot=soot;event.durationMs=uint32_t(now-started_);lastDrop_=now;
        } else if(falling_ && (soot>previous_ || uint32_t(now-lastDrop_)>=holdMs)) changed=finish(EventState::Stopped);
        if(falling_ && uint32_t(now-lastSave_)>=60000) {changed=true;lastSave_=now;}
        seen_=true;boot_=packet.boot;previous_=soot;return changed;
    }
    bool distanceSince(const Packet& packet,bool live,float& distance) const {
        if(!records.count || !records.events[0].odometerValid || (packet.flags&GenericObdMode) || !metricValid(packet,Odometer,live)) return false;
        distance=packet.values[Odometer]-records.events[0].startOdometer;
        return std::isfinite(distance) && distance>=0;
    }
};

struct TrendSample {uint32_t at=0;uint64_t valid[2]{};float values[Count]{};};
class TrendHistory {
    TrendSample* samples_=nullptr;
    unsigned first_=0,count_=0;
    uint32_t last_=0,boot_=0;
    bool seen_=false,generic_=false;
public:
    static constexpr unsigned Capacity=301;
    static constexpr uint32_t WindowMs=600000,SampleMs=2000;
    ~TrendHistory();
    TrendHistory()=default;
    TrendHistory(const TrendHistory&)=delete;
    TrendHistory& operator=(const TrendHistory&)=delete;
    bool begin();
    bool available() const {return samples_!=nullptr;}
    void record(const Packet&,bool live,uint32_t now);
    unsigned count() const {return count_;}
    const TrendSample& at(unsigned index) const {return samples_[(first_+index)%Capacity];}
};
inline bool graphable(Field field) {
    return field<Count && !isCenturyField(field) && field!=Gear && field!=CommandedGear && field!=Selector && field!=ShiftInput &&
        field!=Dimmer && field!=Can2State;
}
struct Drive2Layout {
    static constexpr int Slots=8;
    uint8_t fields[Slots]={Coolant,Atf,BoostPsi,StarterVoltage,Speed,Rpm,EgtPre,FuelRemaining};
    uint8_t cards=0;
};
inline bool valid(const Drive2Layout& layout) {
    bool seen[Count]{};
    for(int slot=0;slot<Drive2Layout::Slots;++slot) {
        const auto field=Field(layout.fields[slot]);
        if(field>=Count || isCenturyField(field) || seen[field] || (!graphable(field) && !(layout.cards&(1u<<slot)))) return false;
        seen[field]=true;
    }
    return true;
}
inline bool validStored(const Drive2Layout& layout) {return valid(layout);}
// Separate NVS keys keep history writes independent of user settings.
class Store {
public:
    static bool load(Settings&,DpfRecords&);
    static bool save(const Settings&);
    static bool save(const DpfRecords&);
    static bool load(DialSettings&);
    static bool save(const DialSettings&);
    static bool load(Drive2Layout&);
    static bool save(const Drive2Layout&);
    static bool load(WarningRecords&);
    static bool save(const WarningRecords&);
};
}
