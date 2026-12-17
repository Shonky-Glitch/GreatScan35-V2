#include "dtc_database.h"
#include "dtc_decoder.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <pgmspace.h>
#define DTC_FLASH PROGMEM
#else
#define DTC_FLASH
#endif

namespace
{
struct DtcDatabaseEntry
{
    uint32_t offset;
    uint16_t key;
};
struct DtcDetailDatabaseEntry
{
    uint32_t offset;
    uint32_t key; // Encoded base code followed by its exact failure-type byte.
};

// An alternate generated header is used only by the native fixture tests.
#ifndef DTC_DATABASE_GENERATED_HEADER
#define DTC_DATABASE_GENERATED_HEADER "dtc_database_generated.h"
#endif
#include DTC_DATABASE_GENERATED_HEADER

template<class Entry>
const char* findDescription(const Entry* entries, size_t count, uint32_t key)
{
    size_t first = 0;
    while (first < count)
    {
        const size_t middle = first + (count - first) / 2;
        if (entries[middle].key < key) first = middle + 1;
        else count = middle;
    }
    // Tables have a trailing sentinel, so the lower bound is always readable.
    return entries[first].key == key && entries[first].offset != UINT32_MAX
               ? dtcDescriptionPool + entries[first].offset : nullptr;
}
}

DtcDescription lookupDtcDescription(const DtcRecord& record)
{
    const uint16_t key = DtcDecoder::baseKey(record);
    const char* text = findDescription(PX2_CONFIRMED_DTC_DATABASE, PX2_CONFIRMED_DTC_DATABASE_COUNT, key);
    if (text) return {text, DtcDescriptionSource::PX2_CONFIRMED};
    const uint32_t detailKey = (static_cast<uint32_t>(key) << 8) | record.low;
    text = findDescription(FORD_DTC_DETAIL_DATABASE, FORD_DTC_DETAIL_DATABASE_COUNT, detailKey);
    if (text) return {text, DtcDescriptionSource::FORD_REFERENCE};
    text = findDescription(FORD_DTC_DATABASE, FORD_DTC_DATABASE_COUNT, key);
    if (text) return {text, DtcDescriptionSource::FORD_REFERENCE};
    text = findDescription(GENERIC_DTC_DATABASE, GENERIC_DTC_DATABASE_COUNT, key);
    if (text) return {text, DtcDescriptionSource::GENERIC};
    return {"Description unavailable", DtcDescriptionSource::UNKNOWN};
}

DtcDescription lookupGenericDtcDescription(uint16_t code)
{
    const char* text = findDescription(GENERIC_DTC_DATABASE, GENERIC_DTC_DATABASE_COUNT, code);
    return text ? DtcDescription{text, DtcDescriptionSource::GENERIC} : DtcDescription{"Description unavailable", DtcDescriptionSource::UNKNOWN};
}

const char* dtcDescriptionSourceName(DtcDescriptionSource source)
{
    switch (source)
    {
    case DtcDescriptionSource::PX2_CONFIRMED: return "PX2_CONFIRMED";
    case DtcDescriptionSource::FORD_REFERENCE: return "FORD_REFERENCE";
    case DtcDescriptionSource::GENERIC: return "GENERIC";
    default: return "UNKNOWN";
    }
}
