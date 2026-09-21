#pragma once

#include "dtc.h"

// Decoding only: no scanner, status interpretation, or description dependency.
class DtcDecoder
{
public:
    static uint16_t baseKey(const DtcRecord& record);
    static bool formatBaseCode(const DtcRecord& record, char* output, size_t size);
    static bool formatCode(const DtcRecord& record, char* output, size_t size);
};
