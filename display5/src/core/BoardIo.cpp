#include <Arduino.h>
#include <Wire.h>
#include "BoardConfig.h"
#include "core/BoardIo.h"
using namespace BoardConfig;
bool BoardIo::send(uint8_t address, uint8_t value) {
    Wire.beginTransmission(address);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}
bool BoardIo::begin() {
    if (!Wire.begin(Sda, Scl, I2cHz)) return false;
    Wire.setTimeOut(I2cTimeoutMs);
    outputs_ = ExpanderInitialOutputs;
    // CH422G uses separate I2C slave addresses for its command registers.
    // Preload outputs with BL off, SD deselected and USB enabled before enabling IO0..7.
    ready_ = send(ExpanderOutputAddress, outputs_) && send(ExpanderSetAddress, 0x01);
    return ready_;
}
bool BoardIo::write(uint8_t pin, bool high) {
    if (!ready_ || pin > 7) return false;
    uint8_t next = high ? outputs_ | (1 << pin) : outputs_ & ~(1 << pin);
    if (!send(ExpanderOutputAddress, next)) return false;
    outputs_ = next;
    return true;
}
bool BoardIo::resetLcd() {
    if (!write(LcdReset, false)) return false;
    delay(LcdResetLowMs); // Startup hardware sequence only.
    if (!write(LcdReset, true)) return false;
    delay(LcdResetHighMs);
    return true;
}
bool BoardIo::resetTouch() {
    pinMode(TouchInterrupt, OUTPUT);
    digitalWrite(TouchInterrupt, LOW);
    delay(TouchIntLowMs);
    if (!write(TouchReset, false)) { pinMode(TouchInterrupt, INPUT); return false; }
    delay(TouchResetLowMs);
    if (!write(TouchReset, true)) { pinMode(TouchInterrupt, INPUT); return false; }
    delay(TouchResetHighMs);
    pinMode(TouchInterrupt, INPUT);
    return true;
}
