#pragma once
#include <stdint.h>
class BoardIo;
class DisplayManager;
class TouchInput {
public:
    bool begin(BoardIo& io, DisplayManager& display);
    bool update(); // Call once per polling interval; false is a bus/protocol failure.
    bool isPressed() const { return pressed_; }
    bool justPressed() const { return pressed_ && !previous_; }
    bool justReleased() const { return !pressed_ && previous_; }
    int x() const { return x_; }
    int y() const { return y_; }
private:
    DisplayManager* display_ = nullptr;
    bool pressed_=false, previous_=false;
    int x_=0,y_=0,rawWidth_=0,rawHeight_=0;
    bool read(uint16_t reg,uint8_t* buffer,uint8_t count);
    bool acknowledge();
};
