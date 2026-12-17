#pragma once
#include <stdint.h>
struct SystemStatus {
    bool psram=false, display=false, touch=false, backlight=false;
    uint32_t psramBytes=0;
    bool verifyPsram();
    void print() const;
};
