#pragma once
#include <stdint.h>
class BoardIo {
public:
    bool begin();
    bool write(uint8_t pin, bool high);
    bool resetLcd();
    bool resetTouch();
private:
    bool ready_ = false;
    uint8_t outputs_ = 0;
    bool send(uint8_t address, uint8_t value);
};
