#pragma once

#include <cstddef>
#include <cstdint>

namespace Century
{
constexpr uint8_t kLiveRequest[] = {0x7e, 0xff, 0x00, 0x32, 0x31, 0x08, 0xab, 0x88};
constexpr size_t kLiveFrameSize = 55;

uint16_t crc16(const uint8_t* data, size_t size);
struct LiveReading
{
    float voltage = 0;
    float currentA = 0;
    uint8_t temperatureC = 0;
    bool temperatureValid = false;
    uint8_t soc = 0;
    bool socValid = false;
};
bool decodeLive(const uint8_t* data, size_t size, LiveReading& reading);
bool fresh(bool valid, uint32_t updatedMs, uint32_t nowMs, uint32_t timeoutMs);

// Bounded stream decoder also tolerates notifications split at a smaller MTU.
class StreamDecoder
{
public:
    void reset();
    size_t feed(const uint8_t* data, size_t size, LiveReading& reading);
private:
    uint8_t buffer_[kLiveFrameSize]{};
    size_t used_ = 0;
};
}
