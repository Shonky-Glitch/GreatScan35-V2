#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "ui/SmoothText.h"
#undef assert
#define assert(condition) do {if(!(condition)){std::fprintf(stderr,"Assertion failed at line %d: %s\n",__LINE__,#condition);std::exit(1);}} while(false)
struct Raster {
    static constexpr int Width=1024,Height=600;
    std::vector<uint16_t> pixels=std::vector<uint16_t>(Width*Height+2,0xBEEF);
    Raster() {for(int i=0;i<Width*Height;++i) pixels[i+1]=background(i%Width,i/Width);}
    static uint16_t background(int x,int y) {return (x+y)&1?0x1082:0x1925;}
    uint16_t pixelColor(int x,int y) const {return x>=0 && x<Width && y>=0 && y<Height?pixels[1+y*Width+x]:0;}
    void drawRgbSpan(int x,int y,const uint16_t* row,int count) {
        if(y<0 || y>=Height) return;
        for(int i=0;i<count;++i) if(x+i>=0 && x+i<Width) pixels[1+y*Width+x+i]=row[i];
    }
};
int main() {
    for(int scale=1;scale<=7;++scale) {
        const auto& font=SmoothFont::font(scale);
        for(int c=32;c<=126;++c) {
            const auto& glyph=SmoothFont::glyph(font,c);
            assert(glyph.width<=96 && glyph.y+glyph.height<=font.lineHeight);
            assert(glyph.offset+(glyph.width*glyph.height+1)/2<=sizeof(SmoothFont::alpha));
        }
        Raster raster;
        const char* text="SHONKYMCSHONK  Aa 0123 / km";
        const auto extent=SmoothText::measure(text,scale);
        assert(extent.width<Raster::Width-16);
        SmoothText::draw(raster,text,8,8,0xFFFF,scale);
        int blended=0,solid=0;
        for(int y=0;y<Raster::Height;++y) for(int x=0;x<Raster::Width;++x) {
            const auto pixel=raster.pixelColor(x,y);
            if(x<8 || x>=8+extent.width || y<8 || y>=8+extent.height) assert(pixel==Raster::background(x,y));
            else if(pixel==0xFFFF) ++solid;
            else if(pixel!=Raster::background(x,y)) ++blended;
        }
        assert(blended>20 && solid>20);
        SmoothText::draw(raster,"Clipped",-20,-10,0xFFFF,scale);
        SmoothText::draw(raster,"Clipped",1010,590,0xFFFF,scale);
        assert(raster.pixels.front()==0xBEEF && raster.pixels.back()==0xBEEF);
    }
    assert(SmoothText::measure("III",2).width<SmoothText::measure("WWW",2).width);
    assert(SmoothText::measure("",2).height==0 && SmoothText::measure(nullptr,2).width==0);
    assert(SmoothText::measure("A\nB",2).height==2*SmoothFont::font(2).lineHeight);
    assert(SmoothText::blend(0xFFFF,0x1925,0)==0x1925 && SmoothText::blend(0xFFFF,0x1925,15)==0xFFFF);
    // Verify antialiasing against each underlying background pixel, not a fixed fill.
    Raster raster;const auto& font=SmoothFont::font(2);const auto& glyph=SmoothFont::glyph(font,'A');
    SmoothText::draw(raster,"A",8,8,0xFFFF,2);
    for(int row=0;row<glyph.height;++row) for(int col=0;col<glyph.width;++col) {
        const int index=row*glyph.width+col;const auto packed=SmoothFont::alpha[glyph.offset+index/2];
        const unsigned alpha=index&1?packed&15:packed>>4;
        const int x=8+glyph.x+col,y=8+glyph.y+row;
        assert(raster.pixelColor(x,y)==SmoothText::blend(0xFFFF,Raster::background(x,y),alpha));
    }
    puts("5B smooth text tests passed: seven sizes, ASCII coverage, proportional metrics, blended edges, multiline text and clipped writes.");
}
