#pragma once

#include "dtc.h"

enum class DtcDescriptionSource : uint8_t
{
    PX2_CONFIRMED,
    FORD_REFERENCE,
    GENERIC,
    UNKNOWN,
};

struct DtcDescription
{
    const char* text;
    DtcDescriptionSource source;
};

// Returned text points into ESP32 memory-mapped flash; caller does not own it.
DtcDescription lookupDtcDescription(const DtcRecord& record);
const char* dtcDescriptionSourceName(DtcDescriptionSource source);
