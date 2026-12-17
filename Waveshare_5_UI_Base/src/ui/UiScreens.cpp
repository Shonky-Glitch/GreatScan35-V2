#include "ui/UiScreens.h"
#include "ui/UiWidgets.h"
#include "ui/UiTheme.h"
#include "ui/StatusBar.h"
#include "core/DisplayManager.h"
#include "core/TouchInput.h"
#include "core/BacklightManager.h"
#include "core/SystemStatus.h"
#include "UiConfig.h"
#include <math.h>
#include <string.h>
namespace { const auto& theme=UiTheme::Dark; }
void UiScreens::begin() { update(); }
Bounds UiScreens::region(int i) const {
    return {int16_t((i&1)?display_.width()-196:16),int16_t(i<2?120:display_.height()-124),180,48};
}
Bounds UiScreens::button(int i) const {
    int w=(display_.width()-64)/3;
    return {int16_t(16+i*(w+16)),370,int16_t(w),60};
}
void UiScreens::setRotation(uint8_t r) {
    display_.setRotation(r&3); active_=-1; pressed_=false;
    pageDirty_=true; touchDirty_=true; controlsDirty_=0x7F;
}
void UiScreens::setNumericValue(const NumericValue& n) {
    char title[32], value[32], units[12];
    snprintf(title,sizeof(title),"%.20s",n.title?n.title:"");
    if (n.valid && isfinite(n.value)) snprintf(value,sizeof(value),"%.2f",n.value);
    else snprintf(value,sizeof(value),"----");
    snprintf(units,sizeof(units),"%.10s",n.units?n.units:"");
    if (strcmp(title,valueTitle_) || strcmp(value,value_) || strcmp(units,units_)) {
        strcpy(valueTitle_,title); strcpy(value_,value); strcpy(units_,units); valueDirty_=true;
    }
}
void UiScreens::handleTouch(const TouchInput& t) {
    if (t.justPressed() && nav_.selectAt(display_,t.x(),t.y())) {
        pageDirty_=true; active_=-1;
    }
    if (pressed_!=t.isPressed() || x_!=t.x() || y_!=t.y()) {
        pressed_=t.isPressed(); x_=t.x(); y_=t.y(); touchDirty_=true;
    }
    if (nav_.selected()!=0) return;
    int next=-1;
    if (pressed_) {
        for (int i=0;i<4;++i) if (region(i).contains(x_,y_)) next=i;
        for (int i=0;i<3;++i) if (button(i).contains(x_,y_)) next=i+4;
    }
    if (t.justPressed() && next>=4) {
        ++counts_[next-4];
        Serial.printf("BUTTON %d pressed (%lu)\n",next-3,static_cast<unsigned long>(counts_[next-4]));
    }
    if (next!=active_ || t.justPressed()) {
        if (active_>=0) controlsDirty_ |= uint8_t(1<<active_);
        if (next>=0) controlsDirty_ |= uint8_t(1<<next);
        active_=next;
    }
}
void UiScreens::drawTouch() {
    char v[32];
    if (pressed_) snprintf(v,sizeof(v),"X:%4d Y:%3d",x_,y_);
    else snprintf(v,sizeof(v),"X:---- Y:---");
    UiWidgets::drawValueCard(display_,pressed_?"TOUCH / PRESSED":"TOUCH / RELEASED",v,"",{16,280,int16_t(display_.width()/2-24),68});
    touchDirty_=false;
}
void UiScreens::drawControls() {
    const char* labels[]={"TOP LEFT","TOP RIGHT","BOTTOM LEFT","BOTTOM RIGHT"};
    for (int i=0;i<4;++i) if (controlsDirty_ & (1<<i)) UiWidgets::drawButton(display_,labels[i],region(i),active_==i);
    for (int i=0;i<3;++i) {
        if (!(controlsDirty_ & (1<<(i+4)))) continue;
        char label[32]; snprintf(label,sizeof(label),"BUTTON %d [%lu]",i+1,static_cast<unsigned long>(counts_[i]%1000));
        UiWidgets::drawButton(display_,label,button(i),active_==i+4);
    }
    controlsDirty_=0;
}
void UiScreens::drawBrightness() {
    char title[32], value[32];
    snprintf(title,sizeof(title),"BRIGHTNESS REQ: %u%%",backlight_.requestedPercent());
    snprintf(value,sizeof(value),"%u%% / ON-OFF ONLY",backlight_.effectivePercent());
    UiWidgets::drawValueCard(display_,title,value,"",{int16_t(display_.width()/2+8),280,int16_t(display_.width()/2-24),68});
    lastBrightness_=backlight_.requestedPercent();
}
void UiScreens::drawPage() {
    display_.clear(theme.background);
    char subtitle[64]; snprintf(subtitle,sizeof(subtitle),"BASE %s  |  %d x %d",UiConfig::BASE_VERSION,display_.width(),display_.height());
    UiWidgets::drawHeader(display_,"WAVESHARE 5 UI BASE",subtitle);
    drawStatusBar(display_,status_);
    nav_.draw(display_);
    if (nav_.selected()==0) {
        int w=(display_.width()-64)/3;
        UiWidgets::drawValueCard(display_,"DISPLAY",status_.display?"OK":"FAIL","",{16,190,int16_t(w),68});
        UiWidgets::drawValueCard(display_,"TOUCH",status_.touch?"OK":"FAIL","",{int16_t(32+w),190,int16_t(w),68});
        UiWidgets::drawValueCard(display_,"PSRAM",status_.psram?"OK / 8 MB":"FAIL","",{int16_t(48+2*w),190,int16_t(w),68});
        drawBrightness();
        controlsDirty_=0x7F; drawTouch(); drawControls();
    } else if (nav_.selected()==1) {
        UiWidgets::drawMessageBox(display_,"PAGE 2 / GENERIC WIDGETS","Application data plugs in here.",{16,124,int16_t(display_.width()-32),80});
        UiWidgets::drawProgressBar(display_,{0.65f,StatusState::Ok},{16,310,int16_t(display_.width()-32),28});
        UiWidgets::drawConnectionIndicator(display_,ConnectionState::Disconnected,{16,358,int16_t(display_.width()-32),42});
        display_.drawText("Static widget examples",16,430,theme.secondaryText,2);
        valueDirty_=true;
    } else {
        UiWidgets::drawMessageBox(display_,"PAGE 3 / PLACEHOLDER","Ready for a derived application.",{16,124,int16_t(display_.width()-32),88});
        UiWidgets::drawValueCard(display_,"BASE VERSION",UiConfig::BASE_VERSION,"",{16,240,int16_t(display_.width()-32),72});
        display_.drawText("Generic display + touch foundation",16,344,theme.secondaryText,2);
    }
    pageDirty_=false;
}
void UiScreens::update() {
    if (pageDirty_) drawPage();
    if (nav_.selected()==0) {
        if (lastBrightness_!=backlight_.requestedPercent()) drawBrightness();
        if (touchDirty_) drawTouch();
        if (controlsDirty_) drawControls();
    } else if (nav_.selected()==1 && valueDirty_) {
        UiWidgets::drawValueCard(display_,valueTitle_,value_,units_,{16,220,int16_t(display_.width()-32),72});
        valueDirty_=false;
    }
}
