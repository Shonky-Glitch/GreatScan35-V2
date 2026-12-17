#include "ui/DashboardFeatures.h"
#include "ui/DriveDials.h"
#include <Preferences.h>
#include <cassert>
#include <cstdio>
#include <limits>
#include <cstdlib>
#undef assert
#define assert(condition) do {if(!(condition)) {std::fprintf(stderr,"Assertion failed at line %d: %s\n",__LINE__,#condition);std::exit(1);}} while(false)
using namespace Telemetry;
using namespace DashboardFeatures;
int main() {
    Settings settings;DpfRecords records;
    assert(valid(settings));
    settings.drive[1]=settings.drive[0];assert(!valid(settings));settings={};
    settings.limits[HotCoolant]=std::numeric_limits<float>::quiet_NaN();assert(!valid(settings));settings={};
    assert(Store::save(settings));settings.limits[HotCoolant]=110;assert(Store::save(settings));
    Settings loaded;assert(Store::load(loaded,records));assert(loaded.limits[HotCoolant]==110);
    TestPreferences::values["settings"].back()^=1;Store::load(loaded,records);assert(loaded.limits[HotCoolant]==105);
    TestPreferences::fail=true;assert(!Store::save(settings));TestPreferences::fail=false;settings={};

    // Load the previous firmware's actual NVS layout, retaining other choices.
    struct LegacySettings {
        uint8_t drive[9]={AuxVoltage,AuxCurrent,AuxSoc,AuxTemp,CenturyState,Speed,Rpm,BoostPsi,Coolant};
        NightMode night=NightMode::Night;
        uint8_t warnings=0x1b;
        float limits[5]={108,130,9,25,11.7f};
    };
    struct LegacyStored {uint32_t magic=0x47534601;LegacySettings data;uint32_t checksum=0;} legacy;
    static_assert(sizeof(LegacySettings)==sizeof(Settings),"Keep existing settings layout compatible");
    legacy.checksum=crc32(&legacy,offsetof(LegacyStored,checksum));
    const auto* legacyBytes=reinterpret_cast<const unsigned char*>(&legacy);
    TestPreferences::values["settings"]={legacyBytes,legacyBytes+sizeof(legacy)};
    assert(Store::load(loaded,records) && valid(loaded));
    assert(loaded.night==NightMode::Night && loaded.warnings==0x13);
    assert(loaded.limits[HotCoolant]==105 && loaded.limits[HotTransmission]==130 && loaded.limits[LowFuel]==9 && loaded.limits[LowStarter]==11.7f);
    for(int i=5;i<9;++i) assert(loaded.drive[i]==legacy.data.drive[i]);
    for(auto field:loaded.drive) assert(!isCenturyField(Field(field)));
    Settings migrated;assert(Store::load(migrated,records));assert(std::memcmp(loaded.drive,migrated.drive,sizeof(loaded.drive))==0);
    assert(migrated.night==loaded.night && migrated.warnings==loaded.warnings && std::memcmp(loaded.limits,migrated.limits,sizeof(loaded.limits))==0);
    migrated.limits[HotCoolant]=100;assert(Store::save(migrated));
    assert(Store::load(loaded,records) && loaded.limits[HotCoolant]==100); // Migration only runs once.
    settings.drive[0]=AuxVoltage;assert(!valid(settings));settings={};
    settings.warnings|=1u<<ReservedWarning;assert(!valid(settings) && !Store::save(settings));settings={};

    Packet packet;set(packet,Coolant,106);set(packet,StarterVoltage,11.5f);set(packet,AuxSoc,1);packet.flags=CenturyConnected;
    WarningMonitor warnings;
    warnings.update(packet,true,settings,0);assert(!warnings.mask());
    warnings.update(packet,true,settings,2999);assert(!warnings.mask());
    warnings.update(packet,true,settings,3000);assert(warnings.mask()==((1<<HotCoolant)|(1<<LowStarter)));
    set(packet,Coolant,104);warnings.update(packet,true,settings,9000);assert(warnings.mask()&(1<<HotCoolant));
    set(packet,Coolant,102);warnings.update(packet,true,settings,10000);
    warnings.update(packet,true,settings,14999);assert(warnings.mask()&(1<<HotCoolant));
    warnings.update(packet,true,settings,15000);assert(!(warnings.mask()&(1<<HotCoolant)));
    set(packet,StarterVoltage,0,false);packet.flags=0;warnings.update(packet,true,settings,16000);assert(!warnings.mask());
    set(packet,Coolant,110);warnings.update(packet,true,settings,UINT32_MAX-1000);
    warnings.update(packet,true,settings,1999);assert(warnings.mask()&(1<<HotCoolant));
    ++packet.boot;warnings.update(packet,true,settings,2000);assert(!warnings.mask());
    warnings.update(packet,true,settings,5000);assert(warnings.mask());
    settings.warnings=0;warnings.update(packet,true,settings,5001);assert(!warnings.mask());settings={};
    warnings.update(packet,true,settings,6000);warnings.update(packet,true,settings,9000);assert(warnings.mask());
    warnings.update(packet,false,settings,9001);assert(!warnings.mask());
    packet.flags=GenericObdMode;warnings.update(packet,true,settings,13000);assert(!warnings.mask());packet.flags=0;

    DpfHistory history;set(packet,Dpf,72);set(packet,Odometer,10000);
    assert(!history.update(packet,true,100));
    set(packet,Dpf,71);assert(history.update(packet,true,200));assert(history.falling());
    assert(history.records.count==1 && history.records.events[0].startSoot==72 && history.records.events[0].endSoot==71);
    set(packet,Dpf,65);assert(!history.update(packet,true,30200));
    assert(history.records.events[0].durationMs==30000);
    history.update(packet,true,150199);assert(history.falling()); // A checkpoint must not extend the hold.
    assert(history.update(packet,true,150200));assert(!history.falling());
    assert(history.records.events[0].state==EventState::Stopped && history.records.events[0].endSoot==65);
    set(packet,Odometer,10123);float distance=0;assert(history.distanceSince(packet,true,distance) && distance==123);
    set(packet,Odometer,9999);assert(!history.distanceSince(packet,true,distance));
    set(packet,Dpf,64);assert(history.update(packet,true,150201));assert(history.records.count==2);
    assert(history.update(packet,false,150202));assert(history.records.events[0].state==EventState::SignalLost);
    set(packet,Dpf,60);history.update(packet,true,150203);set(packet,Dpf,59);history.update(packet,true,150204);
    ++packet.boot;set(packet,Dpf,50);assert(history.update(packet,true,150205));assert(!history.falling());
    assert(history.records.events[0].state==EventState::Restarted);
    set(packet,Dpf,49);history.update(packet,true,150206);assert(Store::save(history.records));
    DpfHistory restarted;Store::load(loaded,restarted.records);assert(restarted.recover());
    assert(restarted.records.events[0].state==EventState::Restarted && !restarted.falling());
    assert(valid(restarted.records));
    for(int i=0;i<12;++i) {set(packet,Dpf,100);history.update(packet,true,160000+i*10);set(packet,Dpf,99);history.update(packet,true,160001+i*10);}
    assert(history.records.count==8 && history.records.events[0].id>history.records.events[7].id);
    history.clear();assert(!history.records.count && !history.falling());
    set(packet,Dpf,70);history.update(packet,true,0,50);set(packet,Dpf,69);history.update(packet,true,1,50);
    history.update(packet,true,50,50);assert(history.falling());history.update(packet,true,51,50);assert(!history.falling());

    TrendHistory trends;assert(trends.begin());
    set(packet,BoostPsi,18);trends.record(packet,true,UINT32_MAX-1000);assert(trends.count()==1);
    trends.record(packet,true,998);assert(trends.count()==1);
    trends.record(packet,true,999);assert(trends.count()==2);
    trends.record(packet,false,2999);assert(trends.count()==3 && !trends.at(2).valid[0] && !trends.at(2).valid[1]);
    for(unsigned i=0;i<400;++i) trends.record(packet,true,5000+i*2000);
    assert(trends.count()==TrendHistory::Capacity);
    for(unsigned i=1;i<trends.count();++i) assert(trends.at(i).at-trends.at(i-1).at==2000);
    ++packet.boot;trends.record(packet,true,900000);assert(trends.count()==1);
    packet.flags=GenericObdMode;trends.record(packet,true,900001);assert(trends.count()==1 && trends.at(0).at==900001);
    assert(graphable(Dpf) && graphable(Coolant) && !graphable(Selector) && !graphable(Count));
    for(int i=0;i<Count;++i) if(isCenturyField(Field(i))) assert(!graphable(Field(i)));
    DialSettings dials;assert(valid(dials) && dials.boostOrange==18 && dials.boostRed==21);
    const auto engine=DriveDials::at(0,settings,dials);
    assert(engine.orange==95 && engine.red==105);
    assert(DriveDials::band(engine,94.9f)==DriveDials::Band::Green);
    assert(DriveDials::band(engine,95)==DriveDials::Band::Orange && DriveDials::band(engine,104.9f)==DriveDials::Band::Orange);
    assert(DriveDials::band(engine,105)==DriveDials::Band::Red);
    const auto transmission=DriveDials::at(1,settings,dials);
    assert(transmission.orange==110 && transmission.red==120);
    auto boost=DriveDials::at(2,settings,dials);
    assert(boost.high==25 && DriveDials::band(boost,17.9f)==DriveDials::Band::Green && DriveDials::band(boost,18)==DriveDials::Band::Orange && DriveDials::band(boost,21)==DriveDials::Band::Red);
    assert(DriveDials::fraction(boost,-1)==0 && DriveDials::fraction(boost,99)==1);
    auto voltage=DriveDials::at(3,settings,dials);
    assert(DriveDials::band(voltage,11.9f)==DriveDials::Band::Red && DriveDials::band(voltage,12.1f)==DriveDials::Band::Orange && DriveDials::band(voltage,14)==DriveDials::Band::Green);
    dials.boostOrange=16.5f;dials.boostRed=22;assert(Store::save(dials));
    DialSettings dialReload;assert(Store::load(dialReload) && dialReload.boostOrange==16.5f && dialReload.boostRed==22);
    dials.boostRed=dials.boostOrange;assert(!valid(dials) && !Store::save(dials));
    TestPreferences::values["drive2"].back()^=1;Store::load(dialReload);assert(dialReload.boostOrange==18);
    Settings warningSettings;Packet alert;alert.boot=123;set(alert,Coolant,105);set(alert,StarterVoltage,11.5f);set(alert,Odometer,12345.6f);
    WarningMonitor alertMonitor;WarningHistory warningHistory;
    alertMonitor.update(alert,true,warningSettings,0);assert(!warningHistory.observe(alert,true,alertMonitor.mask(),warningSettings,0));
    alertMonitor.update(alert,true,warningSettings,3000);assert(warningHistory.observe(alert,true,alertMonitor.mask(),warningSettings,3000));
    assert(warningHistory.records.count==2 && warningHistory.records.events[0].warning==LowStarter && warningHistory.records.events[0].odometerValid);
    assert(warningHistory.records.events[0].value==11.5f && warningHistory.records.events[0].limit==12);
    assert(!warningHistory.observe(alert,true,alertMonitor.mask(),warningSettings,5000));
    assert(Store::save(warningHistory.records));WarningRecords warningReload;assert(Store::load(warningReload) && warningReload.count==2);
    warningHistory.clear();assert(!warningHistory.observe(alert,true,alertMonitor.mask(),warningSettings,5001) && warningHistory.records.count==0);
    for(int i=0;i<14;++i) {warningHistory.observe(alert,true,0,warningSettings,6000+i*10);assert(warningHistory.observe(alert,true,1u<<HotCoolant,warningSettings,6001+i*10));}
    assert(warningHistory.records.count==10 && warningHistory.records.events[0].id>warningHistory.records.events[9].id);
    assert(Store::save(warningHistory.records));TestPreferences::values["warning-log"].back()^=1;
    Store::load(warningReload);assert(warningReload.count==0);
    TestPreferences::fail=true;assert(!Store::save(warningHistory.records));TestPreferences::fail=false;
    Drive2Layout layout;assert(valid(layout));
    std::swap(layout.fields[0],layout.fields[5]);layout.cards=1;assert(Store::save(layout));
    Drive2Layout restored;assert(Store::load(restored) && restored.fields[0]==Rpm && restored.cards==1);
    const auto otherSettings=TestPreferences::values["settings"];
    layout.fields[1]=Rpm;assert(!valid(layout) && !Store::save(layout));layout=Drive2Layout{};
    layout.fields[0]=Selector;assert(!valid(layout));layout.cards=1;assert(Store::save(layout));
    assert(TestPreferences::values["settings"]==otherSettings);
    layout.cards=0x80;assert(!valid(layout));
    TestPreferences::values["drive2-layout"].back()^=1;
    assert(Store::load(restored) && restored.fields[0]==Coolant && restored.cards==0);
    TestPreferences::fail=true;assert(!Store::save(restored));TestPreferences::fail=false;
    for(int i=0;i<Count;++i) if(graphable(Field(i))) {
        const auto dial=DriveDials::forField(Field(i),Settings{},dials,12345);
        assert(dial.field==Field(i) && std::isfinite(dial.low) && std::isfinite(dial.high) && dial.high>dial.low);
        assert(dial.valueScale>0 && DriveDials::fraction(dial,12345*dial.valueScale)<=1);
    }
    const auto timer=DriveDials::forField(EngineSeconds,Settings{},dials,7200);
    assert(std::string(timer.unit)=="min" && std::fabs(7200*timer.valueScale-120)<0.001f);
    const auto speed=DriveDials::forField(Speed,Settings{},dials,250);
    assert(speed.high>=250 && DriveDials::band(speed,250)==DriveDials::Band::Green);
    // Preserve all four prior selections/styles while adding a unique second panel.
    struct OldLayout {uint8_t fields[4]={Speed,Rpm,EgtPre,FuelRemaining};uint8_t cards=5;};
    struct OldStored {uint32_t magic=0x47534c01;OldLayout data;uint32_t checksum=0;} oldLayout;
    oldLayout.checksum=crc32(&oldLayout,offsetof(OldStored,checksum));
    const auto* oldBytes=reinterpret_cast<const unsigned char*>(&oldLayout);
    TestPreferences::values["drive2-layout"]={oldBytes,oldBytes+sizeof(oldLayout)};
    assert(Store::load(restored) && valid(restored) && restored.cards==5);
    for(int slot=0;slot<4;++slot) assert(restored.fields[slot]==oldLayout.data.fields[slot]);
    for(int slot=4;slot<8;++slot) for(int other=0;other<slot;++other) assert(restored.fields[slot]!=restored.fields[other]);
    restored.fields[7]=Selector;restored.cards|=0x80;assert(Store::save(restored));
    Drive2Layout twice;assert(Store::load(twice) && twice.fields[7]==Selector && twice.cards==0x85);
    assert(std::memcmp(restored.fields,twice.fields,sizeof(restored.fields))==0);
    puts("Dashboard feature tests passed: NVS validation/failure, warning delays/margins/rollover, DPF history/recovery/distance/capacity and bounded PSRAM trend sampling/gaps.");
}
