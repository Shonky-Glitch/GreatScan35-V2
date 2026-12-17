#include <Arduino.h>
#include "BoardConfig.h"
#include "UiConfig.h"
#include "core/BoardIo.h"
#include "core/DisplayManager.h"
#include "core/TouchInput.h"
#include "core/BacklightManager.h"
#include "core/SystemStatus.h"
#include "ui/UiScreens.h"
#include "ui/UiTheme.h"
BoardIo boardIo;
DisplayManager display;
TouchInput touch;
BacklightManager backlight;
SystemStatus status;
UiScreens screens(display,backlight,status);
bool ready=false;
void fail(const char* message) {
    ready=false;
    Serial.println(message);
    status.print();
    Serial.println("UI Base halted. Correct the fault and reset.");
    if (display.ready()) {
        display.clear(UiTheme::Dark.background);
        display.drawText(message,16,32,UiTheme::Dark.error);
        display.drawText("Check Serial diagnostics; reset to retry.",16,70,UiTheme::Dark.primaryText);
        if (!backlight.setBacklightPercent(100)) Serial.println("Backlight: FAIL (cannot illuminate error)");
    }
}
void setup() {
    Serial.begin(BoardConfig::SerialBaud);
    Serial.printf("==================================\nWAVESHARE 5 UI BASE\nESP32-S3\n%d x %d\n==================================\n",BoardConfig::Width,BoardConfig::Height);
    Serial.printf("Base version: %s\n",UiConfig::BASE_VERSION);
    if (!status.verifyPsram()) { fail("PSRAM NOT FOUND OR TEST FAILED"); return; }
    if (!boardIo.begin()) { fail("IO EXPANDER INIT FAILED"); return; }
    if (!backlight.begin(boardIo)) { fail("BACKLIGHT INIT FAILED"); return; }
    status.display=display.begin(boardIo);
    if (!status.display) { fail("DISPLAY INIT FAILED"); return; }
    status.touch=touch.begin(boardIo,display);
    if (!status.touch) { fail("TOUCH INIT FAILED"); return; }
    status.backlight=backlight.setBacklightPercent(UiConfig::DefaultBrightness);
    if (!status.backlight) { fail("BACKLIGHT INIT FAILED"); return; }
    status.print();
    Serial.printf("Backlight: requested %u%%, effective %u%% (digital switch)\n",backlight.requestedPercent(),backlight.effectivePercent());
    screens.begin();
    ready=true;
    Serial.println("UI Base Ready");
}
void loop() {
    static uint32_t lastTouch=0,lastUi=0,lastDebug=0;
    const uint32_t now=millis();
    if (ready && uint32_t(now-lastTouch)>=UiConfig::TouchPollMs) {
        lastTouch=now;
        if (!touch.update()) { status.touch=false; fail("TOUCH READ FAILED"); }
        else screens.handleTouch(touch);
    }
    if (ready && uint32_t(now-lastUi)>=UiConfig::RefreshMs) {
        lastUi=now;
        screens.update();
    }
    if (ready && uint32_t(now-lastDebug)>=UiConfig::DebugMs) {
        lastDebug=now;
        Serial.printf("UI alive | heap=%lu PSRAM free=%lu | touch=%s (%d,%d)\n",
            static_cast<unsigned long>(ESP.getFreeHeap()),static_cast<unsigned long>(ESP.getFreePsram()),
            touch.isPressed()?"pressed":"released",touch.x(),touch.y());
    }
    yield();
}
