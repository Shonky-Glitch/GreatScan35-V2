#include "dtc_decoder.h"

namespace
{
char hexDigit(uint8_t value)
{
    return "0123456789ABCDEF"[value & 0x0F];
}
}

uint16_t DtcDecoder::baseKey(const DtcRecord& record)
{
    return (static_cast<uint16_t>(record.high) << 8) | record.middle;
}

bool DtcDecoder::formatBaseCode(const DtcRecord& record, char* output, size_t size)
{
    if (!output || size < 6) return false;
    output[0] = "PCBU"[record.high >> 6];
    output[1] = hexDigit((record.high >> 4) & 3);
    output[2] = hexDigit(record.high);
    output[3] = hexDigit(record.middle >> 4);
    output[4] = hexDigit(record.middle);
    output[5] = '\0';
    return true;
}

bool DtcDecoder::formatCode(const DtcRecord& record, char* output, size_t size)
{
    if (!output || size < 9) return false;
    formatBaseCode(record, output, size);
    // Every stored UDS record includes byte three, including 00. Keep it visible
    // as a hexadecimal suffix; no Ford failure-type meaning is inferred.
    output[5] = ':';
    output[6] = hexDigit(record.low >> 4);
    output[7] = hexDigit(record.low);
    output[8] = '\0';
    return true;
}
