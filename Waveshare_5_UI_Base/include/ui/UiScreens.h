#pragma once
#include "ui/NavigationBar.h"
#include "UiTypes.h"
class DisplayManager; class TouchInput; class BacklightManager; struct SystemStatus;
class UiScreens {
public:
    UiScreens(DisplayManager& d,BacklightManager& b,SystemStatus& s) : display_(d),backlight_(b),status_(s) {}
    void begin();
    void handleTouch(const TouchInput&);
    void update(); // Redraw dirty regions only. Application controls scheduling.
    void setRotation(uint8_t rotation); // Updates layout; touch follows DisplayManager automatically.
    void setNumericValue(const NumericValue& value); // Copies formatted text; no borrowed data lifetime.
private:
    DisplayManager& display_; BacklightManager& backlight_; SystemStatus& status_;
    NavigationBar nav_;
    bool pageDirty_=true, touchDirty_=true, valueDirty_=true;
    uint8_t controlsDirty_=0x7F, lastBrightness_=255;
    bool pressed_=false;
    int x_=0,y_=0,active_=-1;
    uint32_t counts_[3]={0,0,0};
    char valueTitle_[32]="SAMPLE VALUE", value_[32]="0.0", units_[12]="units";
    Bounds region(int i) const;
    Bounds button(int i) const;
    void drawPage();
    void drawTouch();
    void drawBrightness();
    void drawControls();
};
