#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
constexpr int ESP_OK=0,MALLOC_CAP_SPIRAM=1,MALLOC_CAP_8BIT=2,LCD_CLK_SRC_DEFAULT=0;
using esp_err_t=int;
struct TestPanel;
using esp_lcd_panel_handle_t=TestPanel*;
struct esp_lcd_rgb_panel_event_callbacks_t {
    bool (*on_bounce_empty)(esp_lcd_panel_handle_t,void*,int,int,void*)=nullptr;
};
struct TestPanel {esp_lcd_rgb_panel_event_callbacks_t callbacks;void* context=nullptr;};
inline TestPanel* testPanel=nullptr;
inline bool failNextAllocation=false;
struct esp_lcd_rgb_panel_config_t {
    int clk_src=0;
    struct {
        uint32_t pclk_hz=0;
        int h_res=0,v_res=0,hsync_pulse_width=0,hsync_back_porch=0,hsync_front_porch=0;
        int vsync_pulse_width=0,vsync_back_porch=0,vsync_front_porch=0;
        struct {bool pclk_active_neg=false;} flags;
    } timings;
    int data_width=0,bits_per_pixel=0,bounce_buffer_size_px=0,dma_burst_size=0;
    int hsync_gpio_num=0,vsync_gpio_num=0,de_gpio_num=0,pclk_gpio_num=0,disp_gpio_num=0;
    int data_gpio_nums[16]{};
    struct {bool no_fb=false;} flags;
};
inline int esp_lcd_new_rgb_panel(const esp_lcd_rgb_panel_config_t*,TestPanel** panel) {*panel=testPanel=new TestPanel;return ESP_OK;}
inline int esp_lcd_panel_reset(TestPanel*) {return ESP_OK;}
inline int esp_lcd_panel_init(TestPanel*) {return ESP_OK;}
inline int esp_lcd_panel_del(TestPanel* p) {delete p;return ESP_OK;}
inline int esp_lcd_rgb_panel_register_event_callbacks(TestPanel* p,const esp_lcd_rgb_panel_event_callbacks_t* callbacks,void* context) {p->callbacks=*callbacks;p->context=context;return ESP_OK;}
inline const char* esp_err_to_name(int) {return "test error";}
inline void* heap_caps_aligned_calloc(size_t,size_t count,size_t size,int) {return std::calloc(count,size);}
inline void* heap_caps_aligned_alloc(size_t,size_t size,int) {if(failNextAllocation){failNextAllocation=false;return nullptr;}return std::malloc(size);}
inline void* heap_caps_malloc(size_t size,int) {return std::malloc(size);}
inline void heap_caps_free(void* p) {std::free(p);}
// ESP32 pointers are 32-bit; the host's no-op cache API accepts its wider pointer.
inline void Cache_Start_DCache_Preload(uintptr_t,size_t,int) {}
struct TestSerial {template<class... Args> void printf(const char*,Args...) {}};
inline TestSerial Serial;
