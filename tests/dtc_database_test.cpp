#include <cassert>
#include <cstring>
#include <initializer_list>
#include "dtc_decoder.h"
#include "dtc_database.h"

int main()
{
    char code[9];
    // All families and all 16-bit base representations; byte three is untouched.
    for (unsigned key = 0; key <= 0xFFFF; ++key)
    {
        DtcRecord record{static_cast<uint8_t>(key >> 8), static_cast<uint8_t>(key), 0x49, 0x8F};
        assert(DtcDecoder::baseKey(record) == key);
        assert(DtcDecoder::formatCode(record, code, sizeof(code)));
        assert(code[0] == "PCBU"[key >> 14]);
        assert(code[1] == '0' + ((key >> 12) & 3));
        assert(code[2] == "0123456789ABCDEF"[(key >> 8) & 15]);
        assert(code[3] == "0123456789ABCDEF"[(key >> 4) & 15]);
        assert(code[4] == "0123456789ABCDEF"[key & 15]);
        assert(std::strcmp(code + 5, ":49") == 0);
        lookupDtcDescription(record); // Includes keys before/after each table boundary.
        assert(record.low == 0x49 && record.status == 0x8F);
    }
    assert(!DtcDecoder::formatCode({}, code, 8));
    assert(!DtcDecoder::formatBaseCode({}, nullptr, 6));
    assert(!DtcDecoder::formatBaseCode({}, code, 5));
    assert(DtcDecoder::formatBaseCode({0x02, 0x18, 0x49, 8}, code, 6));
    assert(std::strcmp(code, "P0218") == 0);
    const auto missing = lookupDtcDescription({0xFF, 0xFF, 0, 8});
    assert(missing.source == DtcDescriptionSource::UNKNOWN);
    assert(std::strcmp(missing.text, "Description unavailable") == 0);
#ifdef DTC_TEST_FIXTURE
    assert(lookupDtcDescription({0x02, 0x18, 0x49, 8}).source == DtcDescriptionSource::PX2_CONFIRMED);
    assert(std::strcmp(lookupDtcDescription({0x02, 0x18, 0, 8}).text, "Confirmed fixture") == 0);
    assert(lookupDtcDescription({0x80, 0x01, 0, 8}).source == DtcDescriptionSource::FORD_REFERENCE);
    assert(lookupDtcDescription({0x40, 0x01, 0, 8}).source == DtcDescriptionSource::GENERIC);
    assert(lookupDtcDescription({0xC0, 0x01, 0x49, 8}).source == DtcDescriptionSource::FORD_REFERENCE);
    // Identical descriptions across tables share the same flash address.
    assert(lookupDtcDescription({0x80, 0x01, 0, 8}).text == lookupDtcDescription({0x40, 0x01, 0, 8}).text);
    assert(lookupDtcDescription({0x80, 0x01, 0x49, 8}).text == lookupDtcDescription({0x80, 0x01, 0, 8}).text);
    assert(std::strcmp(lookupDtcDescription({0xC0, 0x01, 0x49, 8}).text, "Full reference fixture") == 0);
    assert(std::strcmp(lookupDtcDescription({0, 0, 0, 8}).text, "Minimum full key") == 0);
    assert(std::strcmp(lookupDtcDescription({0xFF, 0xFF, 0xFF, 8}).text, "Maximum full key") == 0);
#else
    const auto hit = lookupDtcDescription({0x02, 0x18, 0x49, 8});
    assert(hit.source == DtcDescriptionSource::FORD_REFERENCE);
    assert(std::strcmp(hit.text, "Transmission Fluid Overtemperature") == 0);
    assert(hit.text == lookupDtcDescription({0x02, 0x18, 0, 4}).text);
    assert(lookupDtcDescription({0x80, 0x01, 0, 8}).source == DtcDescriptionSource::GENERIC);
    assert(lookupDtcDescription({0x40, 0x01, 0, 8}).source == DtcDescriptionSource::GENERIC);
    assert(lookupDtcDescription({0xC0, 0x01, 0x49, 8}).source == DtcDescriptionSource::GENERIC);
    assert(lookupGenericDtcDescription(0x0133).source == DtcDescriptionSource::GENERIC);
    assert(std::strstr(lookupGenericDtcDescription(0x0133).text,"Slow Response"));
    assert(lookupGenericDtcDescription(0x1000).source == DtcDescriptionSource::UNKNOWN);
    assert(lookupGenericDtcDescription(0x3400).source == DtcDescriptionSource::UNKNOWN); // Conflicting reference definitions were excluded.
    struct DetailCase {DtcRecord record;const char* text;};
    const DetailCase details[]={
        {{0x93,0x19,0x11,0x08},"Brake shift interlock output: short to ground"},
        {{0x93,0x19,0x15,0x04},"Brake shift interlock output: short to supply or open circuit"},
        {{0x40,0x31,0x01,0x08},"Left front wheel speed sensor: electrical fault"},
        {{0x40,0x31,0x07,0x04},"Left front wheel speed sensor: mechanical fault"},
        {{0xF0,0x00,0x41,0x08},"Control module: checksum fault"},
        {{0xF0,0x00,0x49,0x04},"Control module: internal electronics fault"},
    };
    for(const auto& entry:details) {
        const auto before=entry.record;
        const auto description=lookupDtcDescription(entry.record);
        assert(description.source==DtcDescriptionSource::FORD_REFERENCE);
        assert(std::strcmp(description.text,entry.text)==0);
        assert(std::memcmp(&before,&entry.record,sizeof(before))==0);
    }
    // Unknown suffixes retain base meanings. Ford-specific references never leak
    // into Generic OBD, even when it returns the same two-byte base code.
    const auto interlock=lookupDtcDescription({0x93,0x19,0x00,8});
    assert(interlock.source==DtcDescriptionSource::FORD_REFERENCE);
    assert(std::strstr(interlock.text,"automatic transmission"));
    assert(lookupDtcDescription({0x93,0x19,0xFF,8}).text==interlock.text);
    assert(lookupGenericDtcDescription(0x9319).source==DtcDescriptionSource::UNKNOWN);
    for(uint16_t base:{uint16_t(0x4031),uint16_t(0xF000)}) {
        const auto generic=lookupGenericDtcDescription(base);
        assert(generic.source==DtcDescriptionSource::GENERIC);
        assert(lookupDtcDescription({uint8_t(base>>8),uint8_t(base),0xFF,8}).text==generic.text);
    }
#endif
    const uint8_t payload[] = {0x59, 2, 0xFF, 2, 0x18, 0x49, 8, 0xC0, 1, 0x87, 4};
    DtcReport moduleA, moduleB;
    assert(parseDtcReport(payload, sizeof(payload), moduleA) == DtcParseResult::Complete);
    assert(parseDtcReport(payload, sizeof(payload), moduleB) == DtcParseResult::Complete);
    assert(moduleA.storedCount == 2 && moduleB.storedCount == 2);
    for (auto* module : {&moduleA, &moduleB})
    {
        assert(module->rawLength == sizeof(payload));
        assert(std::memcmp(module->rawResponse, payload, sizeof(payload)) == 0);
        assert(module->records[0].status == 8 && module->records[1].status == 4);
        assert(module->records[0].low == 0x49 && module->records[1].low == 0x87);
        lookupDtcDescription(module->records[0]);
    }
}
