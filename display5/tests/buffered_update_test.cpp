#include <cassert>
#include <cstdio>
#include <vector>
#include "core/DisplayManager.h"
#include "core/BoardIo.h"
#include "ui/UiWidgets.h"
#include "ui/UiTheme.h"
#include "ui/NavigationBar.h"
#include "ui/DriveDials.h"
#include "UiConfig.h"
#include <cstdlib>
#undef assert
#define assert(condition) do {if(!(condition)) {std::fprintf(stderr,"Assertion failed at line %d: %s\n",__LINE__,#condition);std::exit(1);}} while(false)
uint32_t testNow=0;
constexpr int pixels=BoardConfig::Width*BoardConfig::Height;
using Image=std::vector<uint16_t>;
void readPixels(TestPanel* panel,uint16_t* output,int first,int count) {
    panel->callbacks.on_bounce_empty(panel,output,first,count*sizeof(uint16_t),panel->context);
}
Image capture(TestPanel* panel) {
    Image image(pixels);
    for(int i=0;i<pixels;i+=10240) readPixels(panel,image.data()+i,i,std::min(10240,pixels-i));
    return image;
}
void save(const Image& image,const char* folder,const char* name) {
    auto* file=std::fopen((std::string(folder)+"/"+name+".ppm").c_str(),"wb");assert(file);
    std::fprintf(file,"P6\n1024 600\n255\n");
    for(uint16_t c:image) {unsigned char rgb[]={uint8_t(((c>>11)&31)*255/31),uint8_t(((c>>5)&63)*255/63),uint8_t((c&31)*255/31)};std::fwrite(rgb,1,3,file);}
    std::fclose(file);
}
void page(DisplayManager& display,NavigationBar& navigation) {
    display.clear(UiTheme::Dark.background);
    UiWidgets::drawHeader(display,UiConfig::DashboardTitle,"VEHICLE DASHBOARD");
    navigation.draw(display);
    UiWidgets::drawValueCard(display,"RPM","2150.0","rpm",{16,64,320,134},UiTheme::Readings::Trip);
    UiWidgets::drawValueCard(display,"BOOST","17.2","psi",{16,220,320,134},UiTheme::Readings::Pressure);
}
int main(int argc,char** argv) {
    FrameDamage damage;
    Image a(pixels,42),b(pixels,99);
    assert(damage.empty());
    damage.include(-4,-3,9,8);
    assert(damage.synchronize(a.data(),b.data())==50 && damage.empty());
    for(int y=0;y<BoardConfig::Height;++y) for(int x=0;x<BoardConfig::Width;++x)
        assert(b[y*BoardConfig::Width+x]==(x<5 && y<5?42:99));
    damage.include(2,3,3,2);damage.include(8,3,2,1);
    assert(damage.synchronize(a.data(),b.data())==22);
    damage.include(BoardConfig::Width+1,0,3,1);damage.include(0,0,0,1);
    assert(damage.empty());damage.invalidate();
    assert(damage.synchronize(a.data(),b.data())==pixels*sizeof(uint16_t) && a==b);

    for(uint8_t rotation=0;rotation<4;++rotation) {
        BoardIo io;DisplayManager display,reference;
        assert(display.begin(io));auto* panel=testPanel;
        assert(reference.begin(io));auto* referencePanel=testPanel;
        display.setRotation(rotation);reference.setRotation(rotation);
        display.resetClip();reference.resetClip();NavigationBar navigation;
        page(display,navigation);page(reference,navigation);
        auto previous=capture(panel);assert(previous==capture(referencePanel));
        if(rotation==0 && argc>1) save(previous,argv[1],"before");

        const char* readings[]={"9999.9","1.0","--","0.0","123.4"};
        for(int step=0;step<5;++step) {
            const auto colour=step&1?uint16_t(0xF800):UiTheme::Readings::Trip;
            assert(display.beginBufferedUpdate());
            // Deliberately read the actual production LCD callback while the
            // numeric area is blank in the spare image.
            display.fillRect(22,98,308,90,UiTheme::Dark.card);
            assert(capture(panel)==previous);
            UiWidgets::drawValueCard(display,"RPM",readings[step],"rpm",{16,64,320,134},colour,false);
            UiWidgets::drawValueCard(reference,"RPM",readings[step],"rpm",{16,64,320,134},colour,false);
            assert(capture(panel)==previous);
            Image crossing(pixels);
            readPixels(panel,crossing.data(),0,731); // Publish midway through an LCD frame.
            display.endBufferedUpdate();assert(display.framePending());
            assert(!display.finishBufferedFrame() && !display.beginBufferedUpdate());
            readPixels(panel,crossing.data()+731,731,pixels-731);assert(crossing==previous);
            const auto next=capture(panel);assert(next==capture(referencePanel));
            assert(display.finishBufferedFrame() && !display.framePending());previous=next;
            if(rotation==0 && argc>1 && step==1) save(next,argv[1],"short-red");
            assert(display.beginBufferedUpdate());display.endBufferedUpdate();
            assert(!display.framePending() && capture(panel)==previous); // Idle poll.
        }
        // Direct chrome changes and temporary navigation buffering also need to
        // survive the following spare-image synchronization and pointer swap.
        display.fillRect(400,12,100,20,0x07E0);reference.fillRect(400,12,100,20,0x07E0);
        previous=capture(panel);assert(display.beginBufferedUpdate());
        assert(navigation.selectAt(display,display.width()-20,display.height()-20));
        navigation.draw(display);navigation.draw(reference);
        UiWidgets::drawValueCard(display,"BOOST","9.8","psi",{16,220,320,134},UiTheme::Readings::Pressure,false);
        UiWidgets::drawValueCard(reference,"BOOST","9.8","psi",{16,220,320,134},UiTheme::Readings::Pressure,false);
        assert(capture(panel)==previous);display.endBufferedUpdate();
        assert(capture(panel)==capture(referencePanel) && display.finishBufferedFrame());

        // Exercise the same spare buffer across a horizontal slide, a direct
        // diagnostic frame and the next incremental gauge update.
        assert(display.beginBufferedSlide(64,200));
        display.fillRect(0,64,display.width(),200,0x1234);display.endBufferedSlide();
        reference.fillRect(0,64,reference.width(),200,0x1234);
        display.drawSlide(display.width(),true);capture(panel);assert(!display.finishSlide());
        capture(panel);assert(display.finishSlide());
        assert(capture(panel)==capture(referencePanel));
        assert(display.beginBufferedFrame(64,200,0x4321));
        display.drawText("DTC FRAME",22,90,0xFFFF);display.endBufferedFrame();
        reference.fillRect(0,64,reference.width(),200,0x4321);reference.drawText("DTC FRAME",22,90,0xFFFF);
        assert(capture(panel)==capture(referencePanel) && display.finishBufferedFrame());
        assert(display.beginBufferedUpdate());display.drawPixel(40,80,0xF800);display.endBufferedUpdate();
        reference.drawPixel(40,80,0xF800);
        assert(capture(panel)==capture(referencePanel) && display.finishBufferedFrame());
    }
    // Sweeping the bold needles must exactly match a clean full redraw, with
    // no trails, accumulating label pixels, or changes outside the dial card.
    for(auto field:{Telemetry::Coolant,Telemetry::Atf,Telemetry::BoostPsi,Telemetry::StarterVoltage,Telemetry::Speed,Telemetry::Rpm,Telemetry::EgtPre,Telemetry::FuelRemaining,Telemetry::FuelLevel,Telemetry::Odometer,Telemetry::Steering,Telemetry::EngineSeconds}) {
        BoardIo io;DisplayManager display,reference;
        assert(display.begin(io));auto* panel=testPanel;
        assert(reference.begin(io));auto* referencePanel=testPanel;
        DashboardFeatures::Settings warnings;DriveDials::Settings settings;
        const auto dial=DriveDials::forField(field,warnings,settings);
        const Bounds bounds{16,290,488,210};
        display.clear(0x1234);reference.clear(0x1234);
        for(int step=0;step<=20;++step) {
            const float value=dial.low+(dial.high-dial.low)*(step%2?20-step:step)/20;
            const auto previous=capture(panel);
            assert(display.beginBufferedUpdate());
            UiWidgets::drawDialCard(display,dial,value,true,bounds,step==0);
            UiWidgets::drawDialCard(reference,dial,value,true,bounds,true);
            assert(capture(panel)==previous);
            display.endBufferedUpdate();
            const auto next=capture(panel);
            assert(next==capture(referencePanel) && display.finishBufferedFrame());
            for(int y=0;y<600;++y) for(int x=0;x<1024;++x)
                if(x<bounds.x || x>=bounds.x+bounds.w || y<bounds.y || y>=bounds.y+bounds.h)
                    assert(next[y*1024+x]==0x1234);
        }
    }
    BoardIo io;DisplayManager fallback;assert(fallback.begin(io));
    failNextAllocation=true;assert(!fallback.beginBufferedUpdate());
    fallback.clear(0x1234);assert(fallback.beginBufferedUpdate());
    fallback.endBufferedUpdate();assert(!fallback.framePending());
    puts("5B buffered-update tests passed: production drawing/LCD callback, frozen visible pixels, shorter digits, colour-only changes, idle polls, navigation, slide/DTC reuse, bold dial sweeps, allocation fallback and all rotations.");
}
