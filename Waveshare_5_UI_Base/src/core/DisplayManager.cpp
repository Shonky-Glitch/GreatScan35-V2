#include "core/DisplayManager.h"
#include "core/BoardIo.h"
#include "core/CoordinateMapping.h"
#include <esp_lcd_panel_rgb.h>
#include <algorithm>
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
    c.num_fbs = 1; c.bounce_buffer_size_px = Width * BounceLines;
    c.dma_burst_size = DmaAlignment;
    c.hsync_gpio_num = Hsync; c.vsync_gpio_num = Vsync;
    c.de_gpio_num = De; c.pclk_gpio_num = Pclk; c.disp_gpio_num = Disp;
    for (int i=0;i<DataWidth;++i) c.data_gpio_nums[i] = DataPins[i];
    c.flags.fb_in_psram = true;
    esp_err_t err = esp_lcd_new_rgb_panel(&c, &panel_);
    if (err == ESP_OK) err = esp_lcd_panel_reset(panel_);
    void* buffer = nullptr;
    if (err == ESP_OK) err = esp_lcd_rgb_panel_get_frame_buffer(panel_, 1, &buffer);
    framebuffer_ = static_cast<uint16_t*>(buffer);
    if (err == ESP_OK) {
        std::fill_n(framebuffer_, Width*Height, uint16_t(0));
        err = esp_lcd_panel_init(panel_);
    }
    if (err != ESP_OK) {
        Serial.printf("Display driver: %s\n", esp_err_to_name(err));
        if (panel_) esp_lcd_panel_del(panel_);
        panel_ = nullptr; framebuffer_ = nullptr;
        return false;
    }
    setRotation(Rotation);
    setTextWrap(false);
    return true;
}
void DisplayManager::drawPixel(int16_t x, int16_t y, uint16_t color) {
    if (!framebuffer_ || x<0 || y<0 || x>=width() || y>=height()) return;
    auto p = CoordinateMapping::toNative(x,y,getRotation());
    framebuffer_[p.y*BoardConfig::Width+p.x] = color;
}
void DisplayManager::fillRect(int16_t x,int16_t y,int16_t w,int16_t h,uint16_t color) {
    if (!framebuffer_ || w<=0 || h<=0) return;
    int x0=std::max(0,int(x)), y0=std::max(0,int(y));
    int x1=std::min(int(width()),int(x)+w), y1=std::min(int(height()),int(y)+h);
    if (x1<=x0 || y1<=y0) return;
    auto a=CoordinateMapping::toNative(x0,y0,getRotation());
    auto b=CoordinateMapping::toNative(x1-1,y1-1,getRotation());
    int left=std::min(a.x,b.x), top=std::min(a.y,b.y);
    int right=std::max(a.x,b.x), bottom=std::max(a.y,b.y);
    for (int row=top;row<=bottom;++row)
        std::fill_n(framebuffer_+row*BoardConfig::Width+left,right-left+1,color);
}
void DisplayManager::drawText(const char* text,int x,int y,uint16_t color,uint8_t scale) {
    setTextSize(scale); setTextColor(color); setCursor(x,y); print(text ? text : "");
}
