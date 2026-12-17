#include <Arduino.h>
#include <Wire.h>
#include "core/TouchInput.h"
#include "core/BoardIo.h"
#include "core/DisplayManager.h"
#include "core/CoordinateMapping.h"
namespace { constexpr uint16_t ProductId=0x8140, Resolution=0x8048, Status=0x814E, Points=0x814F; }
bool TouchInput::read(uint16_t reg,uint8_t* buffer,uint8_t count) {
    Wire.beginTransmission(BoardConfig::TouchAddress);
    Wire.write(uint8_t(reg>>8)); Wire.write(uint8_t(reg));
    if (Wire.endTransmission(false)!=0) return false;
    if (Wire.requestFrom(BoardConfig::TouchAddress,count)!=count) return false;
    for (uint8_t i=0;i<count;++i) buffer[i]=Wire.read();
    return true;
}
bool TouchInput::acknowledge() {
    Wire.beginTransmission(BoardConfig::TouchAddress);
    Wire.write(uint8_t(Status>>8)); Wire.write(uint8_t(Status)); Wire.write(uint8_t(0));
    return Wire.endTransmission()==0;
}
bool TouchInput::begin(BoardIo& io,DisplayManager& display) {
    if (!io.resetTouch()) return false;
    uint8_t id[4], size[4];
    if (!read(ProductId,id,4) || id[0]!='9' || id[1]!='1' || id[2]!='1' || !read(Resolution,size,4)) return false;
    rawWidth_=size[0] | (size[1]<<8); rawHeight_=size[2] | (size[3]<<8);
    if (rawWidth_<2 || rawHeight_<2) return false;
    Serial.printf("GT911 native coordinate range: %d x %d\n",rawWidth_,rawHeight_);
    display_=&display;
    return acknowledge();
}
bool TouchInput::update() {
    previous_=pressed_;
    if (!display_) return false;
    uint8_t status=0;
    if (!read(Status,&status,1)) return false;
    if (!(status & 0x80)) return true; // No new packet: retain held/released state.
    uint8_t count=status & 0x0F;
    if (count>5) { acknowledge(); return false; }
    uint8_t points[40];
    if (count && !read(Points,points,count*8)) return false;
    if (!acknowledge()) return false;
    pressed_=count>0;
    if (pressed_) {
        // Deliberately expose the first contact; multi-touch gestures are outside this base.
        auto p=CoordinateMapping::fromTouch(points[1] | (points[2]<<8),points[3] | (points[4]<<8),
                                            rawWidth_,rawHeight_,display_->getRotation());
        x_=p.x; y_=p.y;
    }
    return true;
}
