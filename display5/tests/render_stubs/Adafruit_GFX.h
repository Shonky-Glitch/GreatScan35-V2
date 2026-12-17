#pragma once
#include <Arduino.h>
#include "hardware.h"
#include <algorithm>
#include <cmath>
// Host raster primitives. DisplayManager supplies the production pixel writes,
// clipping, text, damage tracking, PSRAM synchronization and LCD callback.
class Adafruit_GFX {
    int16_t nativeWidth_,nativeHeight_,width_,height_;
    uint8_t rotation_=0;
protected:
    uint8_t textsize_x=1;
public:
    Adafruit_GFX(int16_t w,int16_t h):nativeWidth_(w),nativeHeight_(h),width_(w),height_(h) {}
    virtual ~Adafruit_GFX()=default;
    int16_t width() const {return width_;} int16_t height() const {return height_;}
    void setRotation(uint8_t rotation) {rotation_=rotation&3;width_=(rotation_&1)?nativeHeight_:nativeWidth_;height_=(rotation_&1)?nativeWidth_:nativeHeight_;}
    uint8_t getRotation() const {return rotation_;}
    void setTextWrap(bool) {} void setTextSize(uint8_t size) {textsize_x=size;}
    virtual void drawPixel(int16_t,int16_t,uint16_t)=0;
    void drawLine(int x0,int y0,int x1,int y1,uint16_t colour) {
        const int dx=std::abs(x1-x0),sx=x0<x1?1:-1,dy=-std::abs(y1-y0),sy=y0<y1?1:-1;
        int error=dx+dy;
        for(;;) {drawPixel(x0,y0,colour);if(x0==x1 && y0==y1) break;const int twice=2*error;if(twice>=dy){error+=dy;x0+=sx;}if(twice<=dx){error+=dx;y0+=sy;}}
    }
    void fillCircle(int x,int y,int radius,uint16_t colour) {
        for(int dy=-radius;dy<=radius;++dy) for(int dx=-radius;dx<=radius;++dx) if(dx*dx+dy*dy<=radius*radius) drawPixel(x+dx,y+dy,colour);
    }
    virtual void fillRect(int16_t x,int16_t y,int16_t w,int16_t h,uint16_t colour) {for(int row=0;row<h;++row) for(int col=0;col<w;++col) drawPixel(x+col,y+row,colour);}
    virtual void drawFastHLine(int16_t x,int16_t y,int16_t w,uint16_t colour) {fillRect(x,y,w,1,colour);}
    virtual void drawFastVLine(int16_t x,int16_t y,int16_t h,uint16_t colour) {fillRect(x,y,1,h,colour);}
    void drawRect(int x,int y,int w,int h,uint16_t colour) {fillRect(x,y,w,1,colour);fillRect(x,y+h-1,w,1,colour);fillRect(x,y,1,h,colour);fillRect(x+w-1,y,1,h,colour);}
    void fillRoundRect(int x,int y,int w,int h,int r,uint16_t colour) {
        r=std::min(r,std::min(w,h)/2);
        for(int row=0;row<h;++row) {
            const int dy=row<r?r-row-1:row>=h-r?row-(h-r):0;
            const int inset=dy?std::max(0,r-int(std::sqrt(float(r*r-dy*dy)))):0;
            fillRect(x+inset,y+row,w-2*inset,1,colour);
        }
    }
};
