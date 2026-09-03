#pragma once

#include <cstddef>
#include <cstdint>

namespace DtcProtocol
{
constexpr uint8_t kReadService = 0x19;
constexpr uint8_t kPositiveResponseService = 0x59;
constexpr uint8_t kReportByStatusMask = 0x02;
// Captured from the working FORScan PX2 session in Decoding 2000 log_001.csv.
constexpr uint8_t kConfirmedStatusMask = 0x8F;
constexpr size_t kMaxStoredRecords = 16;
}

struct DtcRecord
{
    uint8_t high = 0;
    uint8_t middle = 0;
    uint8_t low = 0;
    uint8_t status = 0;
};

struct DtcReport
{
    uint8_t availabilityMask = 0;
    size_t reportedCount = 0;
    size_t storedCount = 0;
    bool truncated = false;
    DtcRecord records[DtcProtocol::kMaxStoredRecords] = {};
};

enum class DtcParseResult : uint8_t
{
    Complete,
    InvalidService,
    InvalidSubfunction,
    Malformed,
};

DtcParseResult parseDtcReport(const uint8_t* payload, size_t length, DtcReport& report);
bool formatDtcCode(const DtcRecord& record, char* output, size_t outputSize);
bool formatDtcRaw(const DtcRecord& record, char* output, size_t outputSize);
const char* dtcStatusLabel(uint8_t status);
