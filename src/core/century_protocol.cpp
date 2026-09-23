#include "century_protocol.h"

#include <cstring>

namespace Century
{
namespace
{
constexpr uint8_t kHeader[] = {0x7e, 0x00, 0xff, 0x32, 0x31, 0x37};
}

uint16_t crc16(const uint8_t* data, const size_t size)
{
    uint16_t crc = 0xffff;
    for (size_t i = 0; i < size; ++i)
    {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc & 1) ? (crc >> 1) ^ 0xa001 : crc >> 1;
    }
    return crc;
}

bool decodeLive(const uint8_t* data, const size_t size, LiveReading& reading)
{
    if (!data || size != kLiveFrameSize || std::memcmp(data, kHeader, sizeof(kHeader)) != 0)
        return false;
    const uint16_t checksum = data[53] | (static_cast<uint16_t>(data[54]) << 8);
    if (crc16(data, 53) != checksum) return false;
    const uint16_t millivolts = data[15] | (static_cast<uint16_t>(data[16]) << 8);
    if (millivolts == 0 || millivolts > 20000) return false;
    const uint32_t rawCurrent = static_cast<uint32_t>(data[17]) |
        (static_cast<uint32_t>(data[18]) << 8) |
        (static_cast<uint32_t>(data[19]) << 16) |
        (static_cast<uint32_t>(data[20]) << 24);
    // Explicit two's-complement conversion avoids implementation-defined casts.
    const int64_t milliamps = (rawCurrent & 0x80000000u)
        ? static_cast<int64_t>(rawCurrent) - 0x100000000LL : rawCurrent;
    reading.voltage = millivolts / 1000.0f;
    reading.currentA = milliamps / 1000.0f;
    // All four bytes tracked the app's 22 -> 23 C change. Their individual
    // sensor/aggregation roles and sub-zero encoding are not established yet.
    reading.temperatureValid = data[49] <= 127 && data[49] == data[50] &&
        data[49] == data[51] && data[49] == data[52];
    reading.temperatureC = reading.temperatureValid ? data[49] : 0;
    // The standard 180F/2A19 value stays at 100 while the app's SOC falls.
    // Byte 33 of the live response matches the app's actual charge percentage.
    reading.socValid = data[33] <= 100;
    reading.soc = reading.socValid ? data[33] : 0;
    return true;
}

bool fresh(const bool valid, const uint32_t updatedMs, const uint32_t nowMs, const uint32_t timeoutMs)
{
    return valid && static_cast<uint32_t>(nowMs - updatedMs) < timeoutMs;
}

void StreamDecoder::reset() { used_ = 0; }

size_t StreamDecoder::feed(const uint8_t* data, const size_t size, LiveReading& reading)
{
    if (!data) return 0;
    size_t accepted = 0;
    for (size_t i = 0; i < size; ++i)
    {
        buffer_[used_++] = data[i];
        // Resynchronise after noise, another response type, or a damaged frame.
        while (used_ && std::memcmp(buffer_, kHeader, used_ < sizeof(kHeader) ? used_ : sizeof(kHeader)) != 0)
        {
            --used_;
            std::memmove(buffer_, buffer_ + 1, used_);
        }
        if (used_ == kLiveFrameSize)
        {
            if (decodeLive(buffer_, used_, reading))
            {
                ++accepted;
                used_ = 0;
            }
            else
            {
                --used_;
                std::memmove(buffer_, buffer_ + 1, used_);
            }
        }
    }
    return accepted;
}
}
