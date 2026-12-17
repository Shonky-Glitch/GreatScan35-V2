#include "ui/UiWidgets.h"
#include "ui/UiTheme.h"
#include "core/DisplayManager.h"
#include "UiConfig.h"
#include <math.h>
namespace { const auto& t=UiTheme::Dark;
uint16_t color(StatusState s) { return s==StatusState::Error?t.error:s==StatusState::Warning?t.warning:t.success; }
}
void UiWidgets::drawHeader(DisplayManager& d,const char* title,const char* subtitle) {
    d.fillRect(0,0,d.width(),UiConfig::HeaderHeight,t.background);
    d.drawText(title,16,10,t.primaryText,UiConfig::HeadingFontScale);
    d.drawText(subtitle,16,42,t.secondaryText,UiConfig::BodyFontScale);
}
void UiWidgets::drawCard(DisplayManager& d,const char* title,Bounds b) {
    d.fillRect(b.x,b.y,b.w,b.h,t.card); d.drawRect(b.x,b.y,b.w,b.h,t.border);
    d.drawText(title,b.x+12,b.y+10,t.secondaryText,UiConfig::BodyFontScale);
}
void UiWidgets::drawValueCard(DisplayManager& d,const char* title,const char* value,const char* units,Bounds b) {
    drawCard(d,title,b);
    d.drawText(value,b.x+12,b.y+34,t.primaryText,UiConfig::BodyFontScale);
    if (units && *units) {
        int16_t x,y; uint16_t w,h; d.getTextBounds(value,0,0,&x,&y,&w,&h);
        d.drawText(units,b.x+24+w,b.y+34,t.secondaryText,UiConfig::BodyFontScale);
    }
}
void UiWidgets::drawButton(DisplayManager& d,const char* label,Bounds b,bool pressed,bool selected) {
    uint16_t bg=pressed?t.active:t.card;
    d.fillRect(b.x,b.y,b.w,b.h,bg); d.drawRect(b.x,b.y,b.w,b.h,selected?t.active:t.border);
    d.setTextSize(UiConfig::BodyFontScale);
    int16_t x,y; uint16_t w,h; d.getTextBounds(label,0,0,&x,&y,&w,&h);
    d.drawText(label,b.x+(b.w-w)/2,b.y+(b.h-h)/2,pressed?t.background:t.primaryText,UiConfig::BodyFontScale);
}
void UiWidgets::drawProgressBar(DisplayManager& d,ProgressState p,Bounds b) {
    float f=isfinite(p.fraction)?p.fraction:0;
    f=f<0?0:(f>1?1:f);
    d.fillRect(b.x,b.y,b.w,b.h,t.card); d.drawRect(b.x,b.y,b.w,b.h,t.border);
    if (b.w>4 && b.h>4) d.fillRect(b.x+2,b.y+2,int((b.w-4)*f),b.h-4,color(p.status));
}
void UiWidgets::drawConnectionIndicator(DisplayManager& d,ConnectionState s,Bounds b) {
    d.fillRect(b.x,b.y,b.w,b.h,t.card);
    d.fillRect(b.x+8,b.y+12,12,12,s==ConnectionState::Connected?t.success:s==ConnectionState::Connecting?t.warning:t.secondaryText);
    d.drawText(s==ConnectionState::Connected?"CONNECTED":s==ConnectionState::Connecting?"CONNECTING":"DISCONNECTED",b.x+32,b.y+10,t.primaryText,2);
}
void UiWidgets::drawMessageBox(DisplayManager& d,const char* title,const char* message,Bounds b,StatusState s) {
    drawCard(d,title,b); d.drawRect(b.x,b.y,b.w,b.h,color(s));
    d.drawText(message,b.x+12,b.y+38,t.primaryText,2);
}
