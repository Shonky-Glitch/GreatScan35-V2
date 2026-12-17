#include "obd_dtc.h"
#include <cstdio>
#include <cstring>

namespace ObdDtc
{
bool parse(const uint8_t mode, const uint8_t* data, const size_t length, Report& out)
{
    out = {};
    out.state = State::Malformed;
    if (data) {
        out.rawLength = length < sizeof(out.raw) ? length : sizeof(out.raw);
        std::memcpy(out.raw, data, out.rawLength);
    }
    if (length > sizeof(out.raw)) { out.state = State::Overflow; return false; }
    if (!data || length < 2 || (mode != 3 && mode != 7 && mode != 10) || data[0] != mode + 0x40)
        return false;
    // CAN responses include the count byte; do not guess a legacy/ELM layout.
    out.reportedCount = data[1];
    const size_t required = 2U + 2U * out.reportedCount;
    if (out.reportedCount > MaxCodes || required > length) return false;
    // Some ECUs include zero-filled unused DTC slots in the service payload.
    for (size_t i = required; i < length; ++i) if (data[i] != 0) return false;
    for (size_t i = 0; i < out.reportedCount; ++i) {
        const uint16_t code = static_cast<uint16_t>((data[2 + i * 2] << 8) | data[3 + i * 2]);
        if (code == 0) return false; // padding is not a reported DTC
        out.codes[i] = code;
    }
    out.count = out.reportedCount;
    out.state = out.count ? State::DtcsPresent : State::NoDtcs;
    return true;
}

bool formatCode(uint16_t code, char* output, size_t size)
{
    if (!output || size < 6) return false;
    return std::snprintf(output, size, "%c%01X%03X", "PCBU"[code >> 14],
                         (code >> 12) & 3, code & 0xFFF) == 5;
}

const char* category(uint8_t mode)
{
    return mode == 3 ? "stored" : mode == 7 ? "pending" : mode == 10 ? "permanent" : "unknown";
}

const char* stateName(State state)
{
    switch (state) {
    case State::NotScanned: return "notScanned";
    case State::Waiting: return "waiting";
    case State::NoResponse: return "noResponse";
    case State::NoDtcs: return "noDtcs";
    case State::DtcsPresent: return "dtcsPresent";
    case State::Unsupported: return "unsupported";
    case State::NegativeResponse: return "negativeResponse";
    case State::Malformed: return "malformed";
    case State::Overflow: return "overflow";
    case State::TransportTimeout: return "transportTimeout";
    case State::PendingTimeout: return "pendingTimeout";
    case State::TransmitFailed: return "transmitFailed";
    case State::Cancelled: return "cancelled";
    }
    return "unknown";
}

bool unsupported(uint8_t nrc) { return nrc == 0x11 || nrc == 0x12 || nrc == 0x31; }

const char* negativeResponseName(uint8_t nrc)
{
    switch (nrc) {
    case 0: return "none";
    case 0x10: return "generalReject";
    case 0x11: return "serviceNotSupported";
    case 0x12: return "subFunctionNotSupported";
    case 0x13: return "incorrectMessageLengthOrInvalidFormat";
    case 0x21: return "busyRepeatRequest";
    case 0x22: return "conditionsNotCorrect";
    case 0x24: return "requestSequenceError";
    case 0x31: return "requestOutOfRange";
    case 0x33: return "securityAccessDenied";
    case 0x78: return "responsePending";
    case 0x7E: return "subFunctionNotSupportedInActiveSession";
    case 0x7F: return "serviceNotSupportedInActiveSession";
    default: return "unknownNegativeResponse";
    }
}

void Reader::clear()
{
    for (auto& ecu : reports_) for (auto& report : ecu) report = {};
    for (auto& channel : channels_) { channel.transport.reset(); channel.pending = false; channel.lastMs = 0; }
    active_ = cancelled_ = hasScan_ = sent_ = false;
    modeIndex_ = 0; startedMs_ = sentMs_ = gapMs_ = 0;
}

bool Reader::start(uint32_t nowMs)
{
    if (active_) return false;
    for (auto& ecu : reports_) for (auto& report : ecu) report = {};
    for (auto& channel : channels_) { channel.transport.reset(); channel.pending = false; }
    active_ = hasScan_ = true;
    cancelled_ = sent_ = false;
    modeIndex_ = 0;
    startedMs_ = nowMs;
    gapMs_ = nowMs - 50U;
    return true;
}

void Reader::finish(size_t ecu, State state, uint32_t nowMs)
{
    reports_[ecu][modeIndex_].state = state;
    reports_[ecu][modeIndex_].completedMs = nowMs;
    channels_[ecu].pending = false;
    channels_[ecu].transport.reset();
}

void Reader::cancel(uint32_t nowMs)
{
    if (!active_) return;
    for (auto& ecu : reports_) for (auto& report : ecu)
        if (report.state == State::Waiting || report.state == State::NotScanned) {
            report.state = State::Cancelled;
            report.completedMs = nowMs;
        }
    for (auto& channel : channels_) { channel.transport.reset(); channel.pending = false; }
    active_ = false;
    cancelled_ = true;
}

void Reader::tick(uint32_t nowMs, Send send, void* context, bool maySendRequest)
{
    if (!active_) return;
    if (!sent_) {
        if (!maySendRequest || static_cast<uint32_t>(nowMs - gapMs_) < 50U) return;
        const uint8_t frame[8] = {1, Modes[modeIndex_], 0, 0, 0, 0, 0, 0};
        sent_ = true;
        sentMs_ = nowMs;
        for (size_t ecu = 0; ecu < EcuCount; ++ecu) {
            channels_[ecu].transport.reset();
            channels_[ecu].pending = false;
            reports_[ecu][modeIndex_].state = State::Waiting;
        }
        if (!send || !send(context, 0x7DF, frame, sizeof(frame))) {
            for (size_t ecu = 0; ecu < EcuCount; ++ecu) finish(ecu, State::TransmitFailed, nowMs);
        }
        return;
    }
    const bool absoluteExpired = static_cast<uint32_t>(nowMs - sentMs_) >= AbsoluteTimeoutMs;
    bool receiving = false;
    for (size_t ecu = 0; ecu < EcuCount; ++ecu) {
        auto& channel = channels_[ecu];
        if (channel.transport.active() &&
            (absoluteExpired || channel.transport.expire(nowMs, FrameTimeoutMs)))
            finish(ecu, State::TransportTimeout, nowMs);
        if (channel.pending && (absoluteExpired || static_cast<uint32_t>(nowMs - channel.lastMs) >= PendingTimeoutMs))
            finish(ecu, State::PendingTimeout, nowMs);
        receiving |= channel.pending || channel.transport.active();
    }
    if (receiving || static_cast<uint32_t>(nowMs - sentMs_) < ResponseWindowMs) return;
    for (size_t ecu = 0; ecu < EcuCount; ++ecu)
        if (reports_[ecu][modeIndex_].state == State::Waiting) finish(ecu, State::NoResponse, nowMs);
    sent_ = false;
    gapMs_ = nowMs;
    if (++modeIndex_ == ModeCount) active_ = false;
}

bool Reader::onFrame(uint32_t id, const uint8_t* data, size_t length, uint32_t nowMs, Send send, void* context)
{
    if (!active_ || !sent_ || id < 0x7E8 || id > 0x7EF || !data || length == 0 || length > 8) return false;
    const size_t ecu = id - 0x7E8;
    auto& out = reports_[ecu][modeIndex_];
    auto& channel = channels_[ecu];
    if (out.state != State::Waiting) return false;
    const uint8_t type = data[0] >> 4;
    const size_t offset = type == 0 ? 1 : type == 1 ? 2 : 0;
    if (offset) {
        if (length <= offset) return false;
        // Reject unrelated/late PID, UDS and previous-mode responses before reassembly.
        if (data[offset] != Modes[modeIndex_] + 0x40 &&
            !(data[offset] == 0x7F && length > offset + 1 && data[offset + 1] == Modes[modeIndex_])) return false;
    } else if (type != 2 || !channel.transport.active()) return false;
    if (channel.pending && static_cast<uint32_t>(nowMs - channel.lastMs) >= PendingTimeoutMs) {
        finish(ecu, State::PendingTimeout, nowMs);
        return true;
    }
    if (channel.transport.active() && channel.transport.expire(nowMs, FrameTimeoutMs)) {
        finish(ecu, State::TransportTimeout, nowMs);
        return true;
    }
    if (static_cast<uint32_t>(nowMs - sentMs_) >= AbsoluteTimeoutMs) {
        finish(ecu, channel.pending ? State::PendingTimeout : State::TransportTimeout, nowMs);
        return true;
    }
    const auto result = channel.transport.ingest(id, data, length, nowMs);
    channel.lastMs = nowMs;
    if (result == IsoTpReassembler::Result::Started) {
        channel.pending = false;
        const uint8_t fc[8] = {0x30, 0, 5, 0, 0, 0, 0, 0}; // 5 ms STmin, unlimited block
        if (!send || !send(context, id - 8, fc, sizeof(fc))) finish(ecu, State::TransmitFailed, nowMs);
    } else if (result == IsoTpReassembler::Result::Overflow) {
        const uint8_t fc[8] = {0x32, 0, 0, 0, 0, 0, 0, 0};
        if (send) send(context, id - 8, fc, sizeof(fc));
        finish(ecu, State::Overflow, nowMs);
    } else if (result == IsoTpReassembler::Result::Error) {
        finish(ecu, State::Malformed, nowMs);
    } else if (result == IsoTpReassembler::Result::Complete) {
        const uint8_t* payload = channel.transport.payload();
        const size_t count = channel.transport.payloadLength();
        if (payload[0] == 0x7F) {
            out.rawLength = count;
            std::memcpy(out.raw, payload, count);
            if (count != 3 || payload[1] != Modes[modeIndex_]) {
                finish(ecu, State::Malformed, nowMs);
            } else {
                out.nrc = payload[2];
                if (out.nrc == 0x78) { channel.pending = true; channel.transport.reset(); }
                else finish(ecu, unsupported(out.nrc) ? State::Unsupported : State::NegativeResponse, nowMs);
            }
        } else {
            parse(Modes[modeIndex_], payload, count, out);
            finish(ecu, out.state, nowMs);
        }
    }
    return true;
}
}
