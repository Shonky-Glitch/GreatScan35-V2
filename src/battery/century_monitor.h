#pragma once

#include <cstdint>

namespace CenturyMonitor
{
enum class State : uint8_t { Disabled, Connecting, Discovering, Connected, Retrying, Error };
struct Snapshot
{
    State state = State::Disabled;
    bool connected = false;
    bool voltageValid = false;
    bool socValid = false;
    float voltage = 0;
    float currentA = 0;
    uint8_t temperatureC = 0;
    bool temperatureValid = false;
    uint8_t soc = 0;
    uint32_t voltageMs = 0;
    uint32_t frames = 0;
};

void begin();
Snapshot snapshot();
const char* statusText(const Snapshot& value, uint32_t nowMs);
}
