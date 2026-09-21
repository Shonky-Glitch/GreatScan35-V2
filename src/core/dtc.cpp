#include "dtc.h"
#include "dtc_decoder.h"

#include <cstdio>
#include <cstring>

DtcParseResult parseDtcReport(const uint8_t* payload, const size_t length, DtcReport& report)
{
    report = {};
    if (payload)
    {
        report.rawLength = length < DtcProtocol::kMaxRawResponse ? length : DtcProtocol::kMaxRawResponse;
        std::memcpy(report.rawResponse, payload, report.rawLength);
    }
    if (length > DtcProtocol::kMaxRawResponse)
    {
        report.truncated = true;
        return DtcParseResult::Malformed;
    }
    if (!payload || length < 3)
    {
        return DtcParseResult::Malformed;
    }
    if (payload[0] != DtcProtocol::kPositiveResponseService)
    {
        return DtcParseResult::InvalidService;
    }
    if (payload[1] != DtcProtocol::kReportByStatusMask)
    {
        return DtcParseResult::InvalidSubfunction;
    }

    const size_t recordBytes = length - 3;
    if ((recordBytes % 4U) != 0U)
    {
        return DtcParseResult::Malformed;
    }

    report.availabilityMask = payload[2];
    report.reportedCount = recordBytes / 4U;
    report.storedCount = report.reportedCount < DtcProtocol::kMaxStoredRecords
                             ? report.reportedCount
                             : DtcProtocol::kMaxStoredRecords;
    report.truncated = report.storedCount < report.reportedCount;
    for (size_t index = 0; index < report.storedCount; ++index)
    {
        const size_t offset = 3U + index * 4U;
        DtcRecord& record = report.records[index];
        record.high = payload[offset];
        record.middle = payload[offset + 1U];
        record.low = payload[offset + 2U];
        record.status = payload[offset + 3U];
    }
    return DtcParseResult::Complete;
}

bool formatDtcCode(const DtcRecord& record, char* output, const size_t outputSize)
{
    return DtcDecoder::formatCode(record, output, outputSize);
}

bool formatDtcRaw(const DtcRecord& record, char* output, const size_t outputSize)
{
    if (!output || outputSize < 12U)
    {
        return false;
    }
    return std::snprintf(output, outputSize, "%02X %02X %02X %02X",
                         record.high, record.middle, record.low, record.status) == 11;
}

const char* dtcStatusLabel(const uint8_t status)
{
    constexpr uint8_t kPending = 0x04;
    constexpr uint8_t kConfirmed = 0x08;
    if ((status & (kPending | kConfirmed)) == (kPending | kConfirmed))
    {
        return "Stored / Pending";
    }
    if ((status & kConfirmed) != 0)
    {
        return "Stored";
    }
    if ((status & kPending) != 0)
    {
        return "Pending";
    }
    return "Unknown";
}

bool formatDtcStatus(const uint8_t status, const uint8_t mask, char* output, const size_t size)
{
    if (!output || size < 5) return false;
    std::snprintf(output, size, "0x%02X", status);
    // Unsupported set bits cannot be interpreted confidently.
    if (status & static_cast<uint8_t>(~mask)) return true;
    constexpr const char* flags[] = {"testFailed", "testFailedThisOperationCycle",
        "pendingDTC", "confirmedDTC", "testNotCompletedSinceLastClear",
        "testFailedSinceLastClear", "testNotCompletedThisOperationCycle", "warningIndicatorRequested"};
    for (unsigned int bit = 0; bit < 8; ++bit)
    {
        if (!(status & (1U << bit))) continue;
        const size_t used = std::strlen(output);
        if (used + std::strlen(flags[bit]) + 3 >= size) return false;
        std::snprintf(output + used, size - used, " / %s", flags[bit]);
    }
    return true;
}
