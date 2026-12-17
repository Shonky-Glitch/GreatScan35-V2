#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cmath>
#include "ui/UiScreens.h"
#include "ui/UiTheme.h"
#include "core/DisplayManager.h"
#include "core/BoardIo.h"
#include "core/TouchInput.h"
#include "core/BacklightManager.h"
#include "display_link.h"
#include "FuelLinkMock.h"
#include "dtc_ui.h"
#include "obd_ui.h"
#include "UiConfig.h"
#define CHECK(condition) do {if(!(condition)) {std::fprintf(stderr,"Failed at line %d: %s\n",__LINE__,#condition);std::exit(1);}} while(false)
struct SystemStatus {};
uint32_t testNow=0;
Telemetry::Packet sample;
namespace DisplayLink {
bool snapshot(Telemetry::Packet& out) {out=sample;return true;}
bool result(DisplayControl::Response& out) {return TestFuelLink::result(out);}
String message() {return "Waiting for Autosport...";}
String vinText() {return "MPBUMFF50GX123456";}
bool request(DisplayControl::Action,uint8_t,bool) {CHECK(false);return false;}
bool busy() {return TestFuelLink::pending;}
bool fuelCommand(DisplayControl::Action action,uint16_t amount) {return TestFuelLink::command(action,amount);}
}
namespace DtcUi {
void enter() {CHECK(false);} void touch(int,int) {CHECK(false);} void scroll(int) {CHECK(false);}
void tick(DtcGraphics&,const Telemetry::Packet&,bool,bool) {CHECK(false);}
}
namespace ObdUi {
void enter() {CHECK(false);} void touch(int,int) {CHECK(false);} void scroll(int) {CHECK(false);}
void tick(DtcGraphics&,const Telemetry::Packet&,bool,bool) {CHECK(false);}
}
using Image=std::vector<uint16_t>;
Image capture(TestPanel* panel) {
    Image image(BoardConfig::Width*BoardConfig::Height);
    for(int i=0;i<int(image.size());i+=10240)
        panel->callbacks.on_bounce_empty(panel,image.data()+i,i,std::min(10240,int(image.size())-i)*sizeof(uint16_t),panel->context);
    return image;
}
void save(const Image& image,const char* folder,const char* name) {
    const std::string path=std::string(folder)+"/"+name+".ppm";
    auto* file=std::fopen(path.c_str(),"wb");CHECK(file);std::fprintf(file,"P6\n1024 600\n255\n");
    for(uint16_t c:image) {unsigned char rgb[]={uint8_t(((c>>11)&31)*255/31),uint8_t(((c>>5)&63)*255/63),uint8_t((c&31)*255/31)};std::fwrite(rgb,1,3,file);}
    std::fclose(file);
}
int main(int argc,char** argv) {
    CHECK(argc==2);using namespace Telemetry;
    set(sample,Speed,98.6f);set(sample,Rpm,2150);set(sample,BoostPsi,17.2f);set(sample,Coolant,88);set(sample,Atf,82);
    set(sample,Gear,4);set(sample,Selector,46);set(sample,ShiftInput,458752);set(sample,FuelRemaining,48);
    set(sample,EgtPre,350);set(sample,Dpf,70);set(sample,Odometer,182567.3f);set(sample,Dimmer,0);
    set(sample,StarterVoltage,12.6f);set(sample,StarterCurrent,-2.1f);set(sample,StarterSoc,85);set(sample,StarterTemp,24);sample.flags=Can1Traffic;
    BoardIo io;DisplayManager display;CHECK(display.begin(io));auto* panel=testPanel;
    BacklightManager backlight;SystemStatus status;TouchInput touch;UiScreens ui(display,backlight,status);
    auto settle=[&]() {
        Image image;
        for(int i=0;i<8;++i) {ui.update();image=capture(panel);if(display.framePending()) CHECK(display.finishBufferedFrame());if(ui.refreshIntervalMs()==UiConfig::RefreshMs) return image;}
        CHECK(false);return image;
    };
    auto event=[&](int x,int y,bool down) {touch.sample(x,y,down);ui.handleTouch(touch);};
    auto tap=[&](int x,int y) {event(x,y,true);event(x,y,false);return settle();};
    auto swipe=[&](bool forward) {
        const int from=forward?850:170,to=forward?170:850;
        event(from,490,true);event(to,490,true);event(to,490,false);ui.update();capture(panel);
        testNow+=UiConfig::SlideMs;return settle();
    };
    ui.begin();capture(panel);CHECK(display.finishBufferedFrame());
    for(int i=0;i<300;++i) {testNow+=2000;set(sample,Coolant,88+3*std::sin(i*0.05f));settle();}
    const auto dials=settle();save(dials,argv[1],"drive2");
    const auto second=swipe(true);CHECK(second!=dials);save(second,argv[1],"drive2-page2");
    for(int y=0;y<516;++y) for(int x=0;x<1024;++x) {
        const bool inCard=(x>=16 && x<504 || x>=520 && x<1008) && (y>=64 && y<274 || y>=290 && y<500);
        if(!inCard) CHECK(second[y*1024+x]==dials[y*1024+x]);
    }
    CHECK(swipe(false)==dials);
    const auto day=tap(850,570);save(day,argv[1],"drive-day");tap(100,570);
    set(sample,Coolant,95);set(sample,Atf,115);set(sample,BoostPsi,19);set(sample,StarterVoltage,12.2f);
    const auto orange=settle();save(orange,argv[1],"drive2-orange");
    // Larger open-bottom dials must never clear into the card gaps or navigation.
    for(int y=0;y<600;++y) for(int x=0;x<1024;++x) {
        const bool inCard=(x>=16 && x<504 || x>=520 && x<1008) && (y>=64 && y<274 || y>=290 && y<500);
        if(!inCard) CHECK(orange[y*1024+x]==dials[y*1024+x]);
    }
    set(sample,Coolant,105);set(sample,Atf,125);set(sample,BoostPsi,22);set(sample,StarterVoltage,11);settle();testNow+=3000;save(settle(),argv[1],"drive2-red");
    set(sample,Coolant,88);set(sample,Atf,82);set(sample,BoostPsi,17.2f);set(sample,StarterVoltage,12.6f);settle();
    tap(850,570);tap(850,570);save(tap(850,570),argv[1],"starter-battery");tap(100,570);tap(100,570);
    save(tap(470,24),argv[1],"menu");
    save(tap(180,450),argv[1],"warning-history");tap(100,560);
    save(tap(500,450),argv[1],"drive2-settings");tap(100,560);
    TestFuelLink::meter.beginFull();for(int i=0;i<5000;++i) TestFuelLink::meter.record(0.01,true,true,1000);
    tap(850,450);save(settle(),argv[1],"fuel-calibration");
    save(tap(500,430),argv[1],"fuel-confirm");tap(200,360);tap(100,560);
    save(tap(750,180),argv[1],"warnings");tap(100,560);
    save(tap(200,320),argv[1],"drive-layout");
    save(tap(850,160),argv[1],"gauge-picker");tap(100,560);tap(100,560);
    save(tap(750,320),argv[1],"night-settings");tap(100,560);tap(100,560);
    save(tap(100,260),argv[1],"coolant-graph");tap(100,560);
    set(sample,Dpf,69);settle();testNow+=10000;set(sample,Dpf,60);settle();
    tap(470,24);save(tap(200,180),argv[1],"dpf-history");tap(100,560);tap(100,560);
    save(tap(850,410),argv[1],"dpf-graph");tap(100,560);
    set(sample,Coolant,105);settle();testNow+=3000;
    save(settle(),argv[1],"drive-alert");
    sample.flags|=Dimmed;set(sample,Dimmer,1);
    const auto night=settle();CHECK(night!=day && UiTheme::isNight());save(night,argv[1],"drive-night");
    tap(470,24);save(tap(750,180),argv[1],"warnings-night");
    tap(100,560);tap(100,560);tap(100,570); // Return to DIAL GAUGE.
    sample.flags=Can1Traffic;set(sample,Dimmer,0);set(sample,Coolant,88);set(sample,Atf,82);set(sample,BoostPsi,17);set(sample,StarterVoltage,14);
    settle();testNow+=6000;settle(); // Let the earlier warning clear before previewing custom gauges.
    auto hold=[&](int x,int y) {event(x,y,true);testNow+=800;event(x,y,true);settle();event(x,y,false);return settle();};
    auto choose=[&](Field field) {
        int index=0;while(DashboardMetrics::gaugeField(index)!=field) {++index;CHECK(index<DashboardMetrics::GaugeCount);}
        for(int page=0;page<index/9;++page) tap(620,560);
        tap(176+(index%3)*336,204+(index%9/3)*96);
    };
    save(hold(100,120),argv[1],"drive2-picker");choose(Speed);tap(900,560);
    hold(600,120);choose(Rpm);tap(900,560);
    hold(100,400);choose(EgtPre);tap(900,560);
    hold(600,400);choose(FuelRemaining);save(tap(900,560),argv[1],"drive2-custom-dials");
    hold(100,120);tap(300,126);save(tap(900,560),argv[1],"drive2-mixed");
    save(swipe(true),argv[1],"drive2-custom-page2");
    save(hold(600,120),argv[1],"drive2-page2-picker");choose(Rail);tap(300,126);set(sample,Rail,102.5f);
    save(tap(900,560),argv[1],"drive2-page2-edited");
    puts("Feature render tests passed: real buffered drawing and LCD output for menu, warning limits, layout/picker, night settings, populated graphs, DPF history, warning banner and automatic night palette; no CAN control requests.");
}
