#pragma once

#include <cstddef>
#include <cstdint>

class IsoTpReassembler
{
public:
    static constexpr size_t kCapacity = 256;

    enum class Result : uint8_t
    {
        Ignored,
        Started,
        Continued,
        Complete,
        Error,
        Overflow,
    };

    Result ingest(uint32_t sourceId, const uint8_t* frame, size_t frameLength, uint32_t nowMs);
    bool expire(uint32_t nowMs, uint32_t timeoutMs);
    void reset();

    bool active() const { return active_; }
    const uint8_t* payload() const { return payload_; }
    size_t payloadLength() const { return collected_; }
    uint32_t sourceId() const { return sourceId_; }

private:
    bool active_ = false;
    uint32_t sourceId_ = 0;
    uint32_t lastFrameMs_ = 0;
    size_t expected_ = 0;
    size_t collected_ = 0;
    uint8_t nextSequence_ = 1;
    uint8_t payload_[kCapacity] = {};
};

