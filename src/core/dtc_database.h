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
// Exact Ford failure-type references precede base-code references. Neither the
// stored failure-type byte nor the independent UDS status byte is changed.
DtcDescription lookupDtcDescription(const DtcRecord& record);
// Generic OBD lookups must never fall back to a Ford-specific interpretation.
DtcDescription lookupGenericDtcDescription(uint16_t code);
const char* dtcDescriptionSourceName(DtcDescriptionSource source);
