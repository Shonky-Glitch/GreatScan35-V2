#pragma once

#include "isotp.h"
#include <cstddef>
#include <cstdint>

// Classic CAN, normal 11-bit ISO 15765-4 addressing. No driver ownership.
namespace ObdDtc
{
constexpr uint8_t Modes[] = {0x03, 0x07, 0x0A};
constexpr size_t ModeCount = 3;
constexpr size_t EcuCount = 8; // 7E8..7EF, flow control to 7E0..7E7
constexpr size_t MaxCodes = (IsoTpReassembler::kCapacity - 2) / 2;

enum class State : uint8_t
{
    NotScanned, Waiting, NoResponse, NoDtcs, DtcsPresent, Unsupported,
    NegativeResponse, Malformed, Overflow, TransportTimeout, PendingTimeout,
    TransmitFailed, Cancelled
};

struct Report
{
    State state = State::NotScanned;
    uint8_t nrc = 0;
    uint8_t reportedCount = 0;
    size_t count = 0;
    uint16_t codes[MaxCodes] = {};
    size_t rawLength = 0;
    uint8_t raw[IsoTpReassembler::kCapacity] = {};
    uint32_t completedMs = 0;
};

bool parse(uint8_t mode, const uint8_t* payload, size_t length, Report& report);
bool formatCode(uint16_t code, char* output, size_t size);
const char* stateName(State state);
const char* category(uint8_t mode);
const char* negativeResponseName(uint8_t nrc);
bool unsupported(uint8_t nrc);

class Reader
{
public:
    using Send = bool (*)(void*, uint32_t, const uint8_t*, size_t);
    static constexpr uint32_t ResponseWindowMs = 750;
    static constexpr uint32_t FrameTimeoutMs = 350;
    static constexpr uint32_t PendingTimeoutMs = 5000;
    static constexpr uint32_t AbsoluteTimeoutMs = 10000;
    bool start(uint32_t nowMs);
    void clear();
    void cancel(uint32_t nowMs);
    void tick(uint32_t nowMs, Send send, void* context, bool maySendRequest);
    bool onFrame(uint32_t id, const uint8_t* data, size_t length, uint32_t nowMs,
                 Send send, void* context);
    bool active() const { return active_; }
    bool cancelled() const { return cancelled_; }
    bool hasScan() const { return hasScan_; }
    size_t completedModes() const { return modeIndex_; }
    uint8_t currentMode() const { return active_ ? Modes[modeIndex_] : 0; }
    uint32_t startedMs() const { return startedMs_; }
    const Report& report(size_t ecu, size_t mode) const { return reports_[ecu][mode]; }

private:
    struct Channel
    {
        IsoTpReassembler transport;
        bool pending = false;
        uint32_t lastMs = 0;
    };
    void finish(size_t ecu, State state, uint32_t nowMs);
    bool active_ = false;
    bool cancelled_ = false;
    bool hasScan_ = false;
    bool sent_ = false;
    size_t modeIndex_ = 0;
    uint32_t startedMs_ = 0;
    uint32_t sentMs_ = 0;
    uint32_t gapMs_ = 0;
    Report reports_[EcuCount][ModeCount] = {};
    Channel channels_[EcuCount] = {};
};
}
