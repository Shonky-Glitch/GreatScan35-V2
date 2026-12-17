#pragma once
#include <Adafruit_GFX.h>
#include <esp_lcd_panel_ops.h>
#include "BoardConfig.h"
class BoardIo;
class DisplayManager : public Adafruit_GFX {
public:
    DisplayManager() : Adafruit_GFX(BoardConfig::Width, BoardConfig::Height) {}
    bool begin(BoardIo& io);
    void clear(uint16_t color = 0) { fillRect(0,0,width(),height(),color); }
    void drawPixel(int16_t x, int16_t y, uint16_t color) override;
    void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override;
    void drawFastHLine(int16_t x,int16_t y,int16_t w,uint16_t c) override { fillRect(x,y,w,1,c); }
    void drawFastVLine(int16_t x,int16_t y,int16_t h,uint16_t c) override { fillRect(x,y,1,h,c); }
    void drawText(const char* text, int x, int y, uint16_t color, uint8_t scale=2);
    bool ready() const { return framebuffer_ != nullptr; }
private:
    esp_lcd_panel_handle_t panel_ = nullptr;
    uint16_t* framebuffer_ = nullptr;
};
