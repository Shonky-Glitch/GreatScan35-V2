#pragma once
#include <esp_timer.h>
#include "core/DisplayManager.h"
#include "ui/UiWidgets.h"
#include "ui/UiTheme.h"
#include "ui/NavigationBar.h"
#include "UiConfig.h"
#include "dtc_graphics.h"

inline void runDiagnosticScrollBenchmark(DisplayManager& display) {
    using namespace UiTheme;
    DtcGraphics graphics(display);
    for(int offset:{0,38,76,114,76,0}) {
        const auto firstFrame=display.scanoutFrames();
        const auto started=esp_timer_get_time();
        {
            DtcGraphics::Frame frame(graphics,Dark.background);
            graphics.fillRoundRect(8,56,224,32,5,Dark.card);
            graphics.setTextDatum(MC_DATUM);graphics.setTextColor(Dark.primaryText,Dark.card);
            graphics.drawString("DTC SCROLL TEST",120,72,2);
            graphics.setViewport(0,96,480,125,false);
            for(int i=0;i<14;++i) {
                const int y=96+i*38-offset;if(y+36<96 || y>220) continue;
                graphics.fillRoundRect(8,y,464,34,4,Dark.card);
                graphics.setTextDatum(TL_DATUM);graphics.setTextColor(Dark.primaryText,Dark.card);
                graphics.drawString("BENCH MODULE "+String(i+1),18,y+9,2);
                graphics.setTextDatum(TR_DATUM);graphics.setTextColor(Dark.active,Dark.card);
                graphics.drawString("No DTCs",461,y+9,2);
            }
        }
        const auto drawUs=esp_timer_get_time()-started;
        if(!display.framePending()) {Serial.println("[DTC SCROLL BENCH] FAIL: no buffered frame");return;}
        const auto deadline=millis()+1000;
        bool presented=false;
        while(!(presented=display.finishBufferedFrame()) && int32_t(millis()-deadline)<0) {DisplayLink::tick();delay(1);}
        if(!presented) {Serial.println("[DTC SCROLL BENCH] FAIL: presentation timeout");return;}
        Serial.printf("[DTC SCROLL BENCH] offset=%d draw_us=%lu present_us=%lu lcd_frames=%lu\n",offset,
            (unsigned long)drawUs,(unsigned long)(esp_timer_get_time()-started-drawUs),(unsigned long)(display.scanoutFrames()-firstFrame));
        DisplayLink::tick();
    }
}

inline void runGaugeUpdateBenchmark(DisplayManager& display) {
    using namespace UiTheme;
    auto present=[&]() {
        const auto deadline=millis()+1000;
        while(!display.finishBufferedFrame()) {
            if(int32_t(millis()-deadline)>=0) return false;
            DisplayLink::tick();delay(1);
        }
        return true;
    };
    if(!display.beginBufferedUpdate()) {Serial.println("[GAUGE BENCH] FAIL: no buffer");return;}
    display.clear(Dark.background);
    UiWidgets::drawHeader(display,UiConfig::DashboardTitle,"VEHICLE DASHBOARD");
    NavigationBar navigation;navigation.draw(display);
    for(int i=0;i<3;++i) UiWidgets::drawValueCard(display,"FAST GAUGE","2150.0","rpm",{int16_t(16+i*336),64,320,134},Readings::Motion);
    display.endBufferedUpdate();
    if(!present()) {Serial.println("[GAUGE BENCH] FAIL: baseline timeout");return;}
    const char* values[]={"9999.9","1.0","123.4","123.4","--","2100.0"};
    for(int i=0;i<6;++i) {
        const auto started=esp_timer_get_time();
        if(!display.beginBufferedUpdate()) {Serial.println("[GAUGE BENCH] FAIL: update buffer");return;}
        const auto syncUs=esp_timer_get_time()-started;
        const auto bytes=display.lastUpdateCopyBytes();
        for(int col=0;col<3;++col) UiWidgets::drawValueCard(display,"FAST GAUGE",values[i],"rpm",{int16_t(16+col*336),64,320,134},i==3?Dark.error:Readings::Motion,false);
        display.endBufferedUpdate();
        const auto drawUs=esp_timer_get_time()-started-syncUs;
        if(!present()) {Serial.println("[GAUGE BENCH] FAIL: presentation timeout");return;}
        Serial.printf("[GAUGE BENCH] step=%d sync_bytes=%lu sync_us=%lu draw_us=%lu present_us=%lu\n",i,
            (unsigned long)bytes,(unsigned long)syncUs,(unsigned long)drawUs,(unsigned long)(esp_timer_get_time()-started-syncUs-drawUs));
    }
    if(!display.beginBufferedUpdate()) {Serial.println("[GAUGE BENCH] FAIL: idle buffer");return;}
    display.endBufferedUpdate();
    Serial.printf("[GAUGE BENCH] idle_presented=%u\n",display.framePending());
}

// Opt-in USB bench firmware. Draws local UI samples only; sends no diagnostic commands.
inline void runRenderBenchmark(DisplayManager& display) {
    using namespace UiTheme;
    Serial.println("[UI BENCH] begin");
    const char* values[]={"98.6","2150.0","17.2","88.5","83.9","6.0","42.8","432.1","24.6"};
    const uint16_t colours[]={Readings::Motion,Readings::Trip,Readings::Pressure,Readings::Temperature,Readings::Temperature,Readings::Motion,Readings::Fuel,Readings::Temperature,Readings::Fuel};
    auto cards=[&](int count) {
        for(int i=0;i<count;++i) UiWidgets::drawValueCard(display,"BENCH READING",values[i],i==1?"rpm":"C",
            {int16_t(16+(i%3)*336),int16_t(64+(i/3)*138),320,122},colours[i]);
    };
    for(int iteration=0;iteration<3;++iteration) {
        DisplayLink::tick();
        auto started=esp_timer_get_time();
        display.clear(Dark.background);
        UiWidgets::drawHeader(display,UiConfig::DashboardTitle,"VEHICLE DASHBOARD");
        NavigationBar navigation;navigation.draw(display);cards(9);
        const auto pageUs=esp_timer_get_time()-started;
        started=esp_timer_get_time();
        UiWidgets::drawValueCard(display,"BENCH READING","123456.7","km",{16,64,320,122},Readings::Trip);
        const auto cardUs=esp_timer_get_time()-started;
        started=esp_timer_get_time();
        UiWidgets::drawValueCard(display,"BENCH READING","123456.8","km",{16,64,320,122},Readings::Trip,false);
        const auto valueUs=esp_timer_get_time()-started;
        started=esp_timer_get_time();
        const bool buffered=display.beginBufferedSlide(64,416);
        const auto snapshotUs=esp_timer_get_time()-started;
        started=esp_timer_get_time();
        display.setClip(0,64,1024,416);display.fillRect(0,64,1024,416,Dark.background);cards(iteration==0?3:9);
        display.endBufferedSlide();display.resetClip();
        const auto prepareUs=esp_timer_get_time()-started;
        uint32_t maxPublishUs=0;
        const auto firstFrame=display.scanoutFrames();
        const auto animationStarted=esp_timer_get_time();
        if(buffered) {
            do {
                const auto elapsed=uint32_t((esp_timer_get_time()-animationStarted)/1000);
                started=esp_timer_get_time();
                display.drawSlide(SlideTransition::easedOffset(elapsed,UiConfig::SlideMs,display.width()),iteration%2==0);
                maxPublishUs=std::max(maxPublishUs,uint32_t(esp_timer_get_time()-started));
                DisplayLink::tick();delay(1);
            } while(esp_timer_get_time()-animationStarted<int64_t(UiConfig::SlideMs)*1000);
            display.drawSlide(display.width(),iteration%2==0);
            const auto deadline=millis()+1000;
            bool swapped=false;
            while(!(swapped=display.finishSlide()) && int32_t(millis()-deadline)<0) {DisplayLink::tick();delay(1);}
            if(!swapped) {Serial.println("[UI BENCH] FAIL: scanout swap timeout");return;}
        }
        const auto animationUs=esp_timer_get_time()-animationStarted;
        Serial.printf("[UI BENCH] iteration=%d page_us=%lu card_us=%lu value_us=%lu chrome_us=%lu prepare_%d_us=%lu publish_max_us=%lu animation_us=%lu lcd_frames=%lu bounce_max_us=%lu slide_bounce_max_us=%lu\n",
            iteration,(unsigned long)pageUs,(unsigned long)cardUs,(unsigned long)valueUs,(unsigned long)snapshotUs,iteration==0?3:9,(unsigned long)prepareUs,
            (unsigned long)maxPublishUs,(unsigned long)animationUs,(unsigned long)(display.scanoutFrames()-firstFrame),(unsigned long)display.maxBounceUs(),(unsigned long)display.maxSlideBounceUs());
        delay(20);
    }
    runDiagnosticScrollBenchmark(display);
    runGaugeUpdateBenchmark(display);
    Serial.println("[UI BENCH] done");
}
