#pragma once
#include <Adafruit_GFX.h>
#include <esp_lcd_panel_ops.h>
#include "BoardConfig.h"
#include "core/SlideScanout.h"
#include "core/FrameDamage.h"
class BoardIo;
class DisplayManager : public Adafruit_GFX {
public:
    DisplayManager() : Adafruit_GFX(BoardConfig::Width, BoardConfig::Height) {}
    bool begin(BoardIo& io);
    void clear(uint16_t color = 0) { fillRect(0,0,width(),height(),color); }
    void drawPixel(int16_t x, int16_t y, uint16_t color) override;
    void drawRgbSpan(int x,int y,const uint16_t* pixels,int count);
    void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override;
    void drawFastHLine(int16_t x,int16_t y,int16_t w,uint16_t c) override { fillRect(x,y,w,1,c); }
    void drawFastVLine(int16_t x,int16_t y,int16_t h,uint16_t c) override { fillRect(x,y,1,h,c); }
    void drawText(const char* text, int x, int y, uint16_t color, uint8_t scale=2);
    void getTextBounds(const char* text,int16_t x,int16_t y,int16_t* left,int16_t* top,uint16_t* width,uint16_t* height);
    uint16_t pixelColor(int x,int y) const;
    bool ready() const { return framebuffer_ != nullptr; }
    void setClip(int x,int y,int w,int h) { clipX_=x; clipY_=y; clipW_=w; clipH_=h; }
    void resetClip() { setClip(0,0,width(),height()); }
    bool beginBufferedNavigation();
    void endBufferedNavigation();
    bool beginBufferedSlide(int top,int height);
    void endBufferedSlide() { bufferingSlide_=false; }
    void drawSlide(int offset,bool forward);
    bool finishSlide();
    bool beginBufferedUpdate();
    void endBufferedUpdate();
    bool beginBufferedFrame(int top,int height,uint16_t background);
    void endBufferedFrame();
    bool finishBufferedFrame();
    bool framePending() const {return framePending_;}
#ifdef GREATSCAN_RENDER_BENCHMARK
    uint32_t scanoutFrames() const {return scanoutFrames_.load();}
    uint32_t maxBounceUs() const {return maxBounceUs_.load();}
    uint32_t maxSlideBounceUs() const {return maxSlideBounceUs_.load();}
    uint32_t lastUpdateCopyBytes() const {return lastUpdateCopyBytes_;}
#endif
private:
    static bool fillBounceBuffer(esp_lcd_panel_handle_t,void*,int,int,void*);
    uint16_t* drawingBuffer() { return bufferingSlide_?slideNext_:framebuffer_; }
    int clipX_=0,clipY_=0,clipW_=BoardConfig::Width,clipH_=BoardConfig::Height;
    esp_lcd_panel_handle_t panel_ = nullptr;
    uint16_t* framebuffer_ = nullptr;
    uint16_t* navigationBuffer_ = nullptr;
    bool bufferingNavigation_ = false;
    uint16_t* slideNext_ = nullptr;
    int slideTop_ = 0,slideHeight_ = 0,slideWidth_ = 0;
    bool bufferingSlide_ = false;
    bool framePending_ = false;
    SlideScanout scanout_;
    FrameDamage damage_;
#ifdef GREATSCAN_RENDER_BENCHMARK
    std::atomic<uint32_t> scanoutFrames_{0},maxBounceUs_{0},maxSlideBounceUs_{0};
    uint32_t lastUpdateCopyBytes_=0;
#endif
};
