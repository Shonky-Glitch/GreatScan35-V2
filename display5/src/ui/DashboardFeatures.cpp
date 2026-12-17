#include "ui/DashboardFeatures.h"
#include <Preferences.h>
#include <cstddef>
#include <new>
#ifdef ARDUINO
#include <esp_heap_caps.h>
#endif
namespace DashboardFeatures {
namespace {
struct LegacyDrive2Layout {uint8_t fields[4];uint8_t cards;};
bool validStored(const LegacyDrive2Layout& layout) {
    if(layout.cards&~0x0f) return false;
    bool seen[Count]{};
    for(int slot=0;slot<4;++slot) {
        const auto field=Field(layout.fields[slot]);
        if(field>=Count || isCenturyField(field) || seen[field] || (!graphable(field) && !(layout.cards&(1u<<slot)))) return false;
        seen[field]=true;
    }
    return true;
}
template<class T> struct Stored {uint32_t magic=0;T data{};uint32_t checksum=0;};
constexpr uint32_t SettingsMagic=0x47534602,LegacySettingsMagic=0x47534601,HistoryMagic=0x47534801,DialMagic=0x47534401,WarningMagic=0x47535701;
template<class T> bool read(Preferences& preferences,const char* key,uint32_t magic,T& result) {
    Stored<T> value{};
    if(!preferences.isKey(key) || preferences.getBytesLength(key)!=sizeof(value) || preferences.getBytes(key,&value,sizeof(value))!=sizeof(value) ||
       value.magic!=magic || value.checksum!=Telemetry::crc32(&value,offsetof(Stored<T>,checksum)) || !validStored(value.data)) return false;
    result=value.data;return true;
}
template<class T> bool write(const char* key,uint32_t magic,const T& data) {
    if(!valid(data)) return false;
    Preferences preferences;if(!preferences.begin("greatscan-ui",false)) return false;
    Stored<T> value{};value.magic=magic;value.data=data;
    value.checksum=Telemetry::crc32(&value,offsetof(Stored<T>,checksum));
    const bool saved=preferences.putBytes(key,&value,sizeof(value))==sizeof(value);preferences.end();return saved;
}
}
bool Store::load(Settings& settings,DpfRecords& history) {
    settings=Settings{};history=DpfRecords{};Preferences preferences;
    if(!preferences.begin("greatscan-ui",false)) return false;
    bool migrated=false;
    if(!read(preferences,"settings",SettingsMagic,settings)) {
        migrated=read(preferences,"settings",LegacySettingsMagic,settings);
        // Apply the requested 95/105 C engine bands once to installed settings.
        // Later edits use the new record version and keep their chosen limit.
        if(migrated) settings.limits[HotCoolant]=Settings{}.limits[HotCoolant];
    }
    read(preferences,"dpf-history",HistoryMagic,history);
    preferences.end();
    // Retire only removed choices, preserving the other saved gauges and limits.
    const auto oldWarnings=settings.warnings;settings.warnings&=ActiveWarningMask;
    bool changed=migrated || oldWarnings!=settings.warnings,used[Count]{};
    for(uint8_t field:settings.drive) if(!isCenturyField(Field(field))) used[field]=true;
    const Settings defaults;
    for(int slot=0;slot<9;++slot) if(isCenturyField(Field(settings.drive[slot]))) {
        uint8_t replacement=defaults.drive[slot];
        if(used[replacement]) {
            for(int field=0;field<Count;++field) if(!isCenturyField(Field(field)) && !used[field]) {replacement=field;break;}
        }
        settings.drive[slot]=replacement;used[replacement]=true;changed=true;
    }
    if(changed) Store::save(settings);
    return true;
}
bool Store::save(const Settings& settings) {return write("settings",SettingsMagic,settings);}
bool Store::save(const DpfRecords& records) {return write("dpf-history",HistoryMagic,records);}
bool Store::load(DialSettings& settings) {
    settings=DialSettings{};Preferences preferences;if(!preferences.begin("greatscan-ui",false)) return false;
    read(preferences,"drive2",DialMagic,settings);preferences.end();return true;
}
bool Store::save(const DialSettings& settings) {return write("drive2",DialMagic,settings);}
bool Store::load(Drive2Layout& layout) {
    layout=Drive2Layout{};Preferences preferences;if(!preferences.begin("greatscan-ui",false)) return false;
    bool migrated=false;
    if(!read(preferences,"drive2-layout",0x47534c02,layout)) {
        LegacyDrive2Layout legacy{};
        if(read(preferences,"drive2-layout",0x47534c01,legacy)) {
            for(int slot=0;slot<4;++slot) layout.fields[slot]=legacy.fields[slot];
            layout.cards=legacy.cards;
            bool used[Count]{};
            for(int slot=0;slot<4;++slot) used[layout.fields[slot]]=true;
            const Drive2Layout defaults;
            for(int slot=4;slot<Drive2Layout::Slots;++slot) {
                if(used[layout.fields[slot]]) for(auto field:defaults.fields) if(!used[field]) {layout.fields[slot]=field;break;}
                used[layout.fields[slot]]=true;
            }
            migrated=true;
        }
    }
    preferences.end();
    if(migrated) Store::save(layout);
    return true;
}
bool Store::save(const Drive2Layout& layout) {return write("drive2-layout",0x47534c02,layout);}
bool Store::load(WarningRecords& records) {
    records=WarningRecords{};Preferences preferences;if(!preferences.begin("greatscan-ui",false)) return false;
    read(preferences,"warning-log",WarningMagic,records);preferences.end();return true;
}
bool Store::save(const WarningRecords& records) {return write("warning-log",WarningMagic,records);}
bool TrendHistory::begin() {
    if(samples_) return true;
#ifdef ARDUINO
    samples_=static_cast<TrendSample*>(heap_caps_calloc(Capacity,sizeof(TrendSample),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
#else
    samples_=new(std::nothrow) TrendSample[Capacity]{};
#endif
    return available();
}
TrendHistory::~TrendHistory() {
#ifdef ARDUINO
    heap_caps_free(samples_);
#else
    delete[] samples_;
#endif
}
void TrendHistory::record(const Packet& packet,bool live,uint32_t now) {
    if(!samples_) return;
    const bool generic=packet.flags&GenericObdMode;
    if(live && seen_ && (boot_!=packet.boot || generic_!=generic)) {first_=count_=0;seen_=false;}
    if(live) {boot_=packet.boot;generic_=generic;seen_=true;}
    if(count_ && uint32_t(now-last_)<SampleMs) return;
    last_=now;
    unsigned index;
    if(count_<Capacity) {index=(first_+count_)%Capacity;++count_;}
    else {index=first_;first_=(first_+1)%Capacity;}
    auto& sample=samples_[index];sample={};sample.at=now;
    if(live) {
        for(unsigned i=0;i<Count;++i) if(metricValid(packet,Field(i),true)) {
            sample.valid[i/64]|=uint64_t(1)<<(i%64);sample.values[i]=packet.values[i];
        }
    }
}
}
