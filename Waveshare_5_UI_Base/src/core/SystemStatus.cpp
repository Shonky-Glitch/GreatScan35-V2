#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_psram.h>
#include "BoardConfig.h"
#include "core/SystemStatus.h"
bool SystemStatus::verifyPsram() {
    if (!psramFound()) return false;
    // Arduino getPsramSize() reports heap capacity, which can exclude reserved memory.
    psramBytes=esp_psram_get_size();
    if (psramBytes<BoardConfig::RequiredPsramBytes) return false;
    constexpr size_t Words=16384; // 64 KiB allocation/readback smoke test, not a full memory diagnostic.
    auto p=static_cast<volatile uint32_t*>(heap_caps_malloc(Words*sizeof(uint32_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    if (!p) return false;
    bool ok=true;
    for (uint32_t pattern : {0x55AA55AAu,0xAA55AA55u}) {
        for (size_t i=0;i<Words;++i) p[i]=pattern^i;
        for (size_t i=0;i<Words;++i) if (p[i]!=(pattern^i)) { ok=false; break; }
    }
    heap_caps_free(const_cast<uint32_t*>(p));
    psram=ok;
    return ok;
}
void SystemStatus::print() const {
    Serial.printf("PSRAM: %s (%lu bytes)\nDisplay: %s\nTouch: %s\nBacklight: %s\n",
        psram?"OK":"FAIL",static_cast<unsigned long>(psramBytes),display?"OK":"FAIL",touch?"OK":"FAIL",backlight?"OK":"FAIL");
}
