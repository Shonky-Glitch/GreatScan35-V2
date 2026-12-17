#pragma once
#include <stdint.h>
class BoardIo;
class BacklightManager {
public:
    bool begin(BoardIo& io);
    bool setBacklightPercent(int percent);
    uint8_t requestedPercent() const { return requested_; }
    uint8_t effectivePercent() const { return requested_ ? 100 : 0; }
private:
    BoardIo* io_ = nullptr;
    uint8_t requested_ = 0;
};
