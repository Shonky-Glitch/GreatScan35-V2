#pragma once
#include <esp_async_memcpy.h>
#include <esp_heap_caps.h>
#include <esp_cache.h>
#include <freertos/semphr.h>
#include <algorithm>
#include <cstring>
#include <atomic>
inline bool benchmarkRowDone(async_memcpy_handle_t,async_memcpy_event_t*,void* context) {
    static_cast<std::atomic<unsigned>*>(context)->fetch_add(1,std::memory_order_release);return false;
}

inline bool benchmarkCopyDone(async_memcpy_handle_t,async_memcpy_event_t*,void* context) {
    BaseType_t wake=pdFALSE;xSemaphoreGiveFromISR(static_cast<SemaphoreHandle_t>(context),&wake);return wake==pdTRUE;
}
inline void runMemoryBenchmark() {
    constexpr size_t size=512*1024;
    auto* source=static_cast<uint32_t*>(heap_caps_aligned_alloc(64,size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    auto* destination=static_cast<uint32_t*>(heap_caps_aligned_alloc(64,size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    auto* internal=static_cast<uint8_t*>(heap_caps_aligned_alloc(64,4096,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
    if(!source || !destination || !internal) {heap_caps_free(source);heap_caps_free(destination);heap_caps_free(internal);return;}
    for(size_t i=0;i<size/4;++i) source[i]=uint32_t(i)^0x53A57B2D;
    auto time=esp_timer_get_time();std::memcpy(destination,source,size);const auto cpuUs=esp_timer_get_time()-time;
    time=esp_timer_get_time();std::fill_n(reinterpret_cast<uint16_t*>(destination),size/2,uint16_t(0x1925));const auto fill16Us=esp_timer_get_time()-time;
    time=esp_timer_get_time();std::fill_n(destination,size/4,uint32_t(0x19251925));const auto fill32Us=esp_timer_get_time()-time;
    std::memset(internal,0x25,4096);
    time=esp_timer_get_time();for(size_t i=0;i<size;i+=4096) std::memcpy(reinterpret_cast<uint8_t*>(destination)+i,internal,4096);const auto fillBlockUs=esp_timer_get_time()-time;
    Serial.printf("[MEM BENCH] cpu_us=%lu fill16_us=%lu fill32_us=%lu block_fill_us=%lu\n",(unsigned long)cpuUs,(unsigned long)fill16Us,(unsigned long)fill32Us,(unsigned long)fillBlockUs);
    for(int burst:{16,64}) {
        async_memcpy_handle_t driver=nullptr;async_memcpy_config_t config=ASYNC_MEMCPY_DEFAULT_CONFIG();config.backlog=1;config.dma_burst_size=burst;
        auto error=esp_async_memcpy_install_gdma_ahb(&config,&driver);
        if(error!=ESP_OK) {Serial.printf("[MEM BENCH] DMA install failed: %s\n",esp_err_to_name(error));continue;}
        auto semaphore=xSemaphoreCreateBinary();
        esp_cache_msync(source,size,ESP_CACHE_MSYNC_FLAG_DIR_C2M);
        time=esp_timer_get_time();error=esp_async_memcpy(driver,destination,source,size,benchmarkCopyDone,semaphore);
        const bool completed=error==ESP_OK && xSemaphoreTake(semaphore,pdMS_TO_TICKS(1000))==pdTRUE;
        const auto dmaUs=esp_timer_get_time()-time;
        if(error==ESP_OK && !completed) {Serial.println("[MEM BENCH] DMA timeout; retaining active buffers until reboot");return;}
        esp_cache_msync(destination,size,ESP_CACHE_MSYNC_FLAG_DIR_M2C);
        const bool matches=completed && !std::memcmp(destination,source,size);
        Serial.printf("[MEM BENCH] burst=%d dma_us=%lu match=%d error=%s\n",burst,(unsigned long)dmaUs,matches,esp_err_to_name(error));
        esp_async_memcpy_uninstall(driver);vSemaphoreDelete(semaphore);
    }
    async_memcpy_handle_t driver=nullptr;async_memcpy_config_t config=ASYNC_MEMCPY_DEFAULT_CONFIG();config.backlog=8;config.dma_burst_size=64;
    if(esp_async_memcpy_install_gdma_ahb(&config,&driver)==ESP_OK) {
        std::atomic<unsigned> done{0};unsigned submitted=0;time=esp_timer_get_time();
        for(size_t row=0;row<size/2048;++row) for(int part=0;part<2;++part) {
            while(submitted-done.load(std::memory_order_acquire)>=8) yield();
            auto* src=reinterpret_cast<uint8_t*>(source)+row*2048+(part?0:1024);
            auto* dst=reinterpret_cast<uint8_t*>(destination)+row*2048+part*1024;
            if(esp_async_memcpy(driver,dst,src,1024,benchmarkRowDone,&done)==ESP_OK) ++submitted;
        }
        while(done.load(std::memory_order_acquire)<submitted) yield();
        const auto scatterUs=esp_timer_get_time()-time;
        bool matches=true;
        for(size_t i=0;i<size/4;++i) if(destination[i]!=source[(i/512)*512+(i+256)%512]) {matches=false;break;}
        Serial.printf("[MEM BENCH] scatter_us=%lu match=%d transactions=%u\n",(unsigned long)scatterUs,matches,submitted);
        esp_async_memcpy_uninstall(driver);
    }
    heap_caps_free(source);heap_caps_free(destination);heap_caps_free(internal);
}
