#pragma once

#include "dtc.h"
#include "protocol_types.h"
#include <cstring>

// Versioned, fixed-size NVS blob. Raw payloads are canonical; records are
// reconstructed by the same parser for saved-scan viewing. No pointers persist.
struct DtcScanContext
{
    char sessionId[33] = {};
    int64_t epochSeconds = 0; // Zero means wall-clock time unavailable.
    uint32_t startedMs = 0;
    float rpm = 0;
    float odometerKm = 0;
    bool rpmAvailable = false;
    bool odometerAvailable = false;
    bool canStarted[2] = {};
    uint32_t canLastRxMs[2] = {};
    uint32_t canTxErrors[2] = {};
    uint32_t canTimeouts[2] = {};
};

struct StoredDtcModule
{
    char shortName[12] = {};
    char fullName[64] = {};
    uint32_t requestId = 0;
    uint32_t responseId = 0;
    uint32_t completedMs = 0;
    uint16_t rawLength = 0;
    uint16_t dtcCount = 0;
    uint8_t bus = 0;
    uint8_t raw[DtcProtocol::kMaxRawResponse] = {};
};

struct StoredDtcBaseline
{
    uint32_t magic = 0x47534431;
    uint32_t version = 1;
    char vehicleProfile[16] = "Ford PX2";
    DtcScanContext context{};
    uint32_t completedMs = 0;
    StoredDtcModule modules[FordPx2Profile::ModuleCount] = {};
    uint32_t checksum = 0;
};

inline uint32_t dtcBaselineChecksum(const StoredDtcBaseline& scan)
{
    const auto* bytes = reinterpret_cast<const uint8_t*>(&scan);
    uint32_t hash = 2166136261U;
    for (size_t i = 0; i < offsetof(StoredDtcBaseline, checksum); ++i)
        hash = (hash ^ bytes[i]) * 16777619U;
    return hash;
}

inline bool validDtcBaseline(const StoredDtcBaseline& scan)
{
    if (scan.magic != 0x47534431 || scan.version != 1 ||
        scan.checksum != dtcBaselineChecksum(scan) ||
        std::memcmp(scan.vehicleProfile, "Ford PX2", 9) != 0 ||
        scan.context.sessionId[32] != '\0') return false;
    for (size_t i = 0; i < FordPx2Profile::ModuleCount; ++i)
    {
        const auto& module = scan.modules[i];
        const auto& confirmed = FordPx2Profile::Modules[i];
        if (module.shortName[11] || module.fullName[63] ||
            module.requestId != confirmed.route.requestId ||
            module.responseId != confirmed.route.responseId ||
            module.bus != static_cast<uint8_t>(confirmed.route.bus)) return false;
        DtcReport report;
        if (parseDtcReport(module.raw, module.rawLength, report) != DtcParseResult::Complete ||
            report.truncated || report.reportedCount != module.dtcCount) return false;
    }
    return true;
}
