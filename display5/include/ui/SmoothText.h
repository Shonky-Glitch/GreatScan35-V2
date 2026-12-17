#pragma once
#include "ui/SmoothFont.h"
#include <algorithm>

namespace SmoothText {
struct Extent {int width=0,height=0;};
inline Extent measure(const char* text,uint8_t scale) {
    if(!text || !*text) return {};
    const auto& font=SmoothFont::font(scale);
    int pen=0,width=0,lines=1;
    for(const unsigned char* p=reinterpret_cast<const unsigned char*>(text);*p;++p) {
        if(*p=='\r') continue;
        if(*p=='\n') {pen=0;++lines;continue;}
        const auto& glyph=SmoothFont::glyph(font,*p);
        width=std::max(width,pen+int(glyph.x)+glyph.width);
        pen+=glyph.advance;width=std::max(width,pen);
    }
    return {width,lines*font.lineHeight};
}
inline uint16_t blend(uint16_t foreground,uint16_t background,unsigned alpha) {
    const unsigned inverse=15-alpha;
    const unsigned r=(((foreground>>11)&31)*alpha+((background>>11)&31)*inverse+7)/15;
    const unsigned g=(((foreground>>5)&63)*alpha+((background>>5)&63)*inverse+7)/15;
    const unsigned b=((foreground&31)*alpha+(background&31)*inverse+7)/15;
    return uint16_t((r<<11)|(g<<5)|b);
}
template<class Display> void draw(Display& display,const char* text,int x,int y,uint16_t color,uint8_t scale) {
    if(!text) return;
    const auto& font=SmoothFont::font(scale);
    const int left=x;
    uint16_t pixels[96];
    for(const unsigned char* p=reinterpret_cast<const unsigned char*>(text);*p;++p) {
        if(*p=='\r') continue;
        if(*p=='\n') {x=left;y+=font.lineHeight;continue;}
        const auto& glyph=SmoothFont::glyph(font,*p);
        for(int row=0;row<glyph.height;++row) {
            const int py=y+glyph.y+row;
            int run=-1;
            for(int col=0;col<glyph.width;++col) {
                const unsigned index=row*glyph.width+col;
                const uint8_t packed=SmoothFont::alpha[glyph.offset+index/2];
                const unsigned alpha=index&1?packed&15:packed>>4;
                if(alpha) {
                    const int px=x+glyph.x+col;
                    pixels[col]=alpha==15?color:blend(color,display.pixelColor(px,py),alpha);
                    if(run<0) run=col;
                } else if(run>=0) {
                    display.drawRgbSpan(x+glyph.x+run,py,pixels+run,col-run);run=-1;
                }
            }
            if(run>=0) display.drawRgbSpan(x+glyph.x+run,py,pixels+run,glyph.width-run);
        }
        x+=glyph.advance;
    }
}
}
