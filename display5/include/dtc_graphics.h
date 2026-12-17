#pragma once
#include <core/DisplayManager.h>
// Retain the tested diagnostic view's logical geometry on the larger RGB panel.
enum { TL_DATUM,TR_DATUM,MC_DATUM };
class DtcGraphics {
public:
    explicit DtcGraphics(DisplayManager& display): d_(display) {}
    class Frame {
    public:
        Frame(DtcGraphics& graphics,uint16_t background):display_(graphics.d_),buffered_(display_.beginBufferedFrame(64,440,background)) {
            if(!buffered_) display_.fillRect(32,64,960,440,background);
        }
        ~Frame() {display_.resetClip();if(buffered_) display_.endBufferedFrame();}
        Frame(const Frame&)=delete;
        Frame& operator=(const Frame&)=delete;
    private:
        DisplayManager& display_;
        bool buffered_;
    };
    static int logicalX(int x) { return (x-32)/2; }
    static int logicalY(int y) { return (y+44)/2; }
    void fillRect(int x,int y,int w,int h,uint16_t c) { d_.fillRect(32+x*2,-44+y*2,w*2,h*2,c); }
    void fillRoundRect(int x,int y,int w,int h,int r,uint16_t c) { d_.fillRoundRect(32+x*2,-44+y*2,w*2,h*2,r*2,c); }
    void setTextDatum(int datum) { datum_=datum; }
    void setTextColor(uint16_t foreground,uint16_t) { foreground_=foreground; }
    int textWidth(const String& text,int font) {
        int16_t x,y; uint16_t w,h; d_.setTextSize(font==4?5:3);
        d_.getTextBounds(text.c_str(),0,0,&x,&y,&w,&h); return (w+1)/2;
    }
    void drawString(const String& text,int x,int y,int font) {
        const uint8_t size=font==4?5:3;
        d_.setTextSize(size); int16_t bx,by; uint16_t w,h;
        d_.getTextBounds(text.c_str(),0,0,&bx,&by,&w,&h);
        int px=32+x*2,py=-44+y*2;
        if(datum_==TR_DATUM) px-=w;
        if(datum_==MC_DATUM) { px-=w/2; py-=h/2; }
        d_.drawText(text.c_str(),px,py,foreground_,size);
    }
    void setViewport(int x,int y,int w,int h,bool) { d_.setClip(32+x*2,-44+y*2,w*2,h*2); }
    void resetViewport() { d_.resetClip(); }
private:
    DisplayManager& d_;
    int datum_=TL_DATUM;
    uint16_t foreground_=0xffff;
};
