#include "core/DisplayManager.h"
#include "core/BoardIo.h"
#include "core/CoordinateMapping.h"
#include "core/SlideTransition.h"
#include "ui/SmoothText.h"
#include <esp_lcd_panel_rgb.h>
#include <algorithm>
#include <esp_heap_caps.h>
#include "UiConfig.h"
#include <cstring>
#include <esp32s3/rom/cache.h>
#ifdef GREATSCAN_RENDER_BENCHMARK
#include <esp_timer.h>
#endif
bool DisplayManager::begin(BoardIo& io) {
    using namespace BoardConfig;
    if (!io.resetLcd()) return false;
    esp_lcd_rgb_panel_config_t c = {};
    c.clk_src = LCD_CLK_SRC_DEFAULT;
    c.timings.pclk_hz = PixelClockHz;
    c.timings.h_res = Width; c.timings.v_res = Height;
    c.timings.hsync_pulse_width = Hpw; c.timings.hsync_back_porch = Hbp; c.timings.hsync_front_porch = Hfp;
    c.timings.vsync_pulse_width = Vpw; c.timings.vsync_back_porch = Vbp; c.timings.vsync_front_porch = Vfp;
    c.timings.flags.pclk_active_neg = PclkActiveNegative;
    c.data_width = DataWidth; c.bits_per_pixel = BitsPerPixel;
    c.flags.no_fb = true; c.bounce_buffer_size_px = Width * BounceLines;
    c.dma_burst_size = DmaAlignment;
    c.hsync_gpio_num = Hsync; c.vsync_gpio_num = Vsync;
    c.de_gpio_num = De; c.pclk_gpio_num = Pclk; c.disp_gpio_num = Disp;
    for (int i=0;i<DataWidth;++i) c.data_gpio_nums[i] = DataPins[i];
    framebuffer_=static_cast<uint16_t*>(heap_caps_aligned_calloc(DmaAlignment,Width*Height,sizeof(uint16_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if(!framebuffer_) return false;
    scanout_.setFramebuffer(framebuffer_);
    esp_err_t err = esp_lcd_new_rgb_panel(&c, &panel_);
    if (err == ESP_OK) err = esp_lcd_panel_reset(panel_);
    esp_lcd_rgb_panel_event_callbacks_t callbacks={};
    callbacks.on_bounce_empty=fillBounceBuffer;
    if (err == ESP_OK) err=esp_lcd_rgb_panel_register_event_callbacks(panel_,&callbacks,this);
    if (err == ESP_OK) err = esp_lcd_panel_init(panel_);
    if (err != ESP_OK) {
        Serial.printf("Display driver: %s\n", esp_err_to_name(err));
        if (panel_) esp_lcd_panel_del(panel_);
        heap_caps_free(framebuffer_);scanout_.setFramebuffer(nullptr);
        panel_ = nullptr; framebuffer_ = nullptr;
        return false;
    }
    setRotation(Rotation);
    setTextWrap(false);
    return true;
}
bool DisplayManager::fillBounceBuffer(esp_lcd_panel_handle_t,void* buffer,int position,int bytes,void* context) {
    auto* display=static_cast<DisplayManager*>(context);
#ifdef GREATSCAN_RENDER_BENCHMARK
    const auto started=esp_timer_get_time();
#endif
    display->scanout_.fill(static_cast<uint16_t*>(buffer),position,bytes/sizeof(uint16_t));
    const int nextPosition=(position+bytes/int(sizeof(uint16_t)))%(BoardConfig::Width*BoardConfig::Height);
    if(const auto* source=display->scanout_.normalPrefetch(nextPosition))
        Cache_Start_DCache_Preload(reinterpret_cast<uintptr_t>(source),bytes,0);
#ifdef GREATSCAN_RENDER_BENCHMARK
    const auto elapsed=uint32_t(esp_timer_get_time()-started);
    if(elapsed>display->maxBounceUs_.load()) display->maxBounceUs_.store(elapsed);
    if(display->scanout_.slidingFrame() && elapsed>display->maxSlideBounceUs_.load()) display->maxSlideBounceUs_.store(elapsed);
    if(position==0) display->scanoutFrames_.store(display->scanoutFrames_.load()+1);
#endif
    return false;
}
void DisplayManager::drawPixel(int16_t x, int16_t y, uint16_t color) {
    if (!framebuffer_ || x<0 || y<0 || x>=width() || y>=height() || x<clipX_ || y<clipY_ || x>=clipX_+clipW_ || y>=clipY_+clipH_) return;
    if(bufferingNavigation_) {
        if(y>=height()-UiConfig::NavHeight) navigationBuffer_[(y-(height()-UiConfig::NavHeight))*width()+x]=color;
        return;
    }
    auto p = CoordinateMapping::toNative(x,y,getRotation());
    drawingBuffer()[p.y*BoardConfig::Width+p.x] = color;
    if(slideNext_) damage_.include(p.x,p.y,1,1);
}
void DisplayManager::fillRect(int16_t x,int16_t y,int16_t w,int16_t h,uint16_t color) {
    if (!framebuffer_ || w<=0 || h<=0) return;
    int x0=std::max(0,int(x)), y0=std::max(0,int(y));
    int x1=std::min(int(width()),int(x)+w), y1=std::min(int(height()),int(y)+h);
    x0=std::max(x0,clipX_); y0=std::max(y0,clipY_);
    x1=std::min(x1,clipX_+clipW_); y1=std::min(y1,clipY_+clipH_);
    if (x1<=x0 || y1<=y0) return;
    if(bufferingNavigation_) {
        y0=std::max(y0,height()-UiConfig::NavHeight);
        for(int row=y0;row<y1;++row)
            std::fill_n(navigationBuffer_+(row-(height()-UiConfig::NavHeight))*width()+x0,x1-x0,color);
        return;
    }
    auto a=CoordinateMapping::toNative(x0,y0,getRotation());
    auto b=CoordinateMapping::toNative(x1-1,y1-1,getRotation());
    int left=std::min(a.x,b.x), top=std::min(a.y,b.y);
    int right=std::max(a.x,b.x), bottom=std::max(a.y,b.y);
    for (int row=top;row<=bottom;++row)
        std::fill_n(drawingBuffer()+row*BoardConfig::Width+left,right-left+1,color);
    if(slideNext_) damage_.include(left,top,right-left+1,bottom-top+1);
}
void DisplayManager::drawRgbSpan(int x,int y,const uint16_t* pixels,int count) {
    if(!framebuffer_ || !pixels || count<=0 || y<0 || y>=height() || y<clipY_ || y>=clipY_+clipH_) return;
    const int left=std::max({0,x,clipX_}),right=std::min({int(width()),x+count,clipX_+clipW_});
    if(right<=left) return;
    pixels+=left-x;count=right-left;
    if(bufferingNavigation_) {
        if(y>=height()-UiConfig::NavHeight) std::memcpy(navigationBuffer_+(y-(height()-UiConfig::NavHeight))*width()+left,pixels,count*sizeof(uint16_t));
    } else if(getRotation()==0) std::memcpy(drawingBuffer()+y*BoardConfig::Width+left,pixels,count*sizeof(uint16_t));
    else for(int col=0;col<count;++col) {
        const auto p=CoordinateMapping::toNative(left+col,y,getRotation());
        drawingBuffer()[p.y*BoardConfig::Width+p.x]=pixels[col];
    }
    if(!bufferingNavigation_ && slideNext_) {
        const auto a=CoordinateMapping::toNative(left,y,getRotation());
        const auto b=CoordinateMapping::toNative(right-1,y,getRotation());
        damage_.include(std::min(a.x,b.x),std::min(a.y,b.y),abs(b.x-a.x)+1,abs(b.y-a.y)+1);
    }
}
bool DisplayManager::beginBufferedNavigation() {
    if(!framebuffer_) return false;
    // Reserve enough for either rotation; the normal landscape strip uses 168 KiB.
    if(!navigationBuffer_) navigationBuffer_=static_cast<uint16_t*>(heap_caps_malloc(std::max(BoardConfig::Width,BoardConfig::Height)*UiConfig::NavHeight*sizeof(uint16_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    bufferingNavigation_=navigationBuffer_!=nullptr;
    return bufferingNavigation_;
}
bool DisplayManager::beginBufferedSlide(int top,int height) {
    if(!framebuffer_ || bufferingSlide_ || framePending_ || top<0 || height<=0 || top+height>this->height()) return false;
    if(!slideNext_) {
        slideNext_=static_cast<uint16_t*>(heap_caps_aligned_alloc(BoardConfig::DmaAlignment,BoardConfig::Width*BoardConfig::Height*sizeof(uint16_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
        if(slideNext_) damage_.invalidate(); // The new spare image is uninitialized.
    }
    if(!slideNext_ || !scanout_.prepare(slideNext_,top,height,getRotation())) return false;
    slideTop_=top;slideHeight_=height;slideWidth_=width();
    // Only copy the stationary chrome. The current image itself is the outgoing
    // panel; neither animation image will be written while the LCD reads it.
    const auto a=CoordinateMapping::toNative(0,top,getRotation());
    const auto b=CoordinateMapping::toNative(width()-1,top+height-1,getRotation());
    const int left=std::min(a.x,b.x),right=std::max(a.x,b.x)+1;
    const int first=std::min(a.y,b.y),last=std::max(a.y,b.y)+1;
    uint16_t staging[BoardConfig::Width];
    auto copy=[&](int row,int x,int count) {
        if(count<=0) return;
        const int at=row*BoardConfig::Width+x;
        std::memcpy(staging,framebuffer_+at,count*sizeof(uint16_t));
        std::memcpy(slideNext_+at,staging,count*sizeof(uint16_t));
    };
    for(int row=0;row<BoardConfig::Height;++row) {
        if(row<first || row>=last) copy(row,0,BoardConfig::Width);
        else {copy(row,0,left);copy(row,right,BoardConfig::Width-right);}
    }
    bufferingSlide_=true;
    return true;
}
void DisplayManager::drawSlide(int offset,bool forward) {
    if(framebuffer_ && slideNext_ && slideWidth_==width()) scanout_.request(offset,forward);
}
bool DisplayManager::finishSlide() {
    if(!scanout_.finish()) return false;
    auto* previous=framebuffer_;framebuffer_=scanout_.framebuffer();slideNext_=previous;
    return true;
}
bool DisplayManager::beginBufferedUpdate() {
    if(!beginBufferedSlide(0,height())) return false;
#ifdef GREATSCAN_RENDER_BENCHMARK
    lastUpdateCopyBytes_=damage_.synchronize(framebuffer_,slideNext_);
#else
    damage_.synchronize(framebuffer_,slideNext_);
#endif
    return true;
}
void DisplayManager::endBufferedUpdate() {
    if(!bufferingSlide_) return;
    endBufferedSlide();
    // Idle telemetry polls neither publish a frame nor touch visible pixels.
    if(!damage_.empty()) framePending_=scanout_.present();
}
bool DisplayManager::beginBufferedFrame(int top,int height,uint16_t background) {
    if(!beginBufferedSlide(top,height)) return false;
    resetClip();
    // Initialize the complete incoming strip, including the diagnostic margins.
    fillRect(0,top,width(),height,background);
    return true;
}
void DisplayManager::endBufferedFrame() {
    if(!bufferingSlide_) return;
    endBufferedSlide();
    framePending_=scanout_.present();
}
bool DisplayManager::finishBufferedFrame() {
    if(!framePending_) return true;
    if(!scanout_.finishPresentation()) return false;
    auto* previous=framebuffer_;framebuffer_=scanout_.framebuffer();slideNext_=previous;
    framePending_=false;
    return true;
}
void DisplayManager::endBufferedNavigation() {
    if(!bufferingNavigation_) return;
    bufferingNavigation_=false;
    const int top=height()-UiConfig::NavHeight;
    for(int row=0;row<UiConfig::NavHeight;++row) {
        const auto* source=navigationBuffer_+row*width();
        if(getRotation()==0) std::memcpy(drawingBuffer()+(top+row)*BoardConfig::Width,source,width()*sizeof(uint16_t));
        else for(int col=0;col<width();++col) {
            const auto p=CoordinateMapping::toNative(col,top+row,getRotation());
            drawingBuffer()[p.y*BoardConfig::Width+p.x]=source[col];
        }
    }
    if(slideNext_) {
        const auto a=CoordinateMapping::toNative(0,top,getRotation());
        const auto b=CoordinateMapping::toNative(width()-1,height()-1,getRotation());
        damage_.include(std::min(a.x,b.x),std::min(a.y,b.y),abs(b.x-a.x)+1,abs(b.y-a.y)+1);
    }
}
void DisplayManager::drawText(const char* text,int x,int y,uint16_t color,uint8_t scale) {
    setTextSize(scale);
    SmoothText::draw(*this,text,x,y,color,scale);
}
void DisplayManager::getTextBounds(const char* text,int16_t x,int16_t y,int16_t* left,int16_t* top,uint16_t* width,uint16_t* height) {
    const auto extent=SmoothText::measure(text,textsize_x);
    *left=x;*top=y;*width=extent.width;*height=extent.height;
}
uint16_t DisplayManager::pixelColor(int x,int y) const {
    if(!framebuffer_ || x<0 || y<0 || x>=width() || y>=height()) return 0;
    if(bufferingNavigation_) {
        return y>=height()-UiConfig::NavHeight?navigationBuffer_[(y-height()+UiConfig::NavHeight)*width()+x]:0;
    }
    const auto p=CoordinateMapping::toNative(x,y,getRotation());
    return (bufferingSlide_?slideNext_:framebuffer_)[p.y*BoardConfig::Width+p.x];
}
