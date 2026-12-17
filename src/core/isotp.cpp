#include "isotp.h"

#include <algorithm>
#include <cstring>

void IsoTpReassembler::reset()
{
    active_ = false;
    sourceId_ = 0;
    lastFrameMs_ = 0;
    expected_ = 0;
    collected_ = 0;
    nextSequence_ = 1;
}

bool IsoTpReassembler::expire(const uint32_t nowMs, const uint32_t timeoutMs)
{
    if (active_ && static_cast<uint32_t>(nowMs - lastFrameMs_) > timeoutMs)
    {
        reset();
        return true;
    }
    return false;
}

IsoTpReassembler::Result IsoTpReassembler::ingest(
    const uint32_t sourceId,
    const uint8_t* frame,
    const size_t frameLength,
    const uint32_t nowMs)
{
    if (!frame || frameLength == 0)
    {
        return Result::Ignored;
    }

    if (active_ && sourceId != sourceId_) return Result::Ignored;
    if (frameLength > 8) { reset(); return Result::Error; }

    const uint8_t frameType = frame[0] >> 4;
    if (active_ && (frameType == 0 || frameType == 1)) { reset(); return Result::Error; }
    if (frameType == 0x0)
    {
        const size_t length = frame[0] & 0x0F;
        if (length == 0 || length > frameLength - 1 || length > kCapacity)
        {
            reset();
            return Result::Error;
        }

        reset();
        sourceId_ = sourceId;
        std::memcpy(payload_, &frame[1], length);
        expected_ = length;
        collected_ = length;
        lastFrameMs_ = nowMs;
        return Result::Complete;
    }

    if (frameType == 0x1)
    {
        if (frameLength != 8)
        {
            reset();
            return Result::Error;
        }

        const size_t totalLength = (static_cast<size_t>(frame[0] & 0x0F) << 8) | frame[1];
        if (totalLength <= 7)
        {
            reset();
            return Result::Error;
        }
        if (totalLength > kCapacity) { reset(); return Result::Overflow; }

        reset();
        active_ = true;
        sourceId_ = sourceId;
        expected_ = totalLength;
        lastFrameMs_ = nowMs;

        const size_t available = frameLength - 2;
        const size_t copyLength = std::min(available, expected_);
        std::memcpy(payload_, &frame[2], copyLength);
        collected_ = copyLength;

        if (collected_ >= expected_)
        {
            active_ = false;
            return Result::Complete;
        }
        return Result::Started;
    }

    if (frameType == 0x2)
    {
        if (!active_ || sourceId != sourceId_ || frameLength < 2)
        {
            return Result::Ignored;
        }

        const uint8_t sequence = frame[0] & 0x0F;
        if (sequence != nextSequence_)
        {
            reset();
            return Result::Error;
        }

        const size_t remaining = expected_ - collected_;
        const size_t available = frameLength - 1;
        if (remaining > available && frameLength != 8) { reset(); return Result::Error; }
        const size_t copyLength = std::min(remaining, available);
        if (collected_ + copyLength > kCapacity)
        {
            reset();
            return Result::Error;
        }

        std::memcpy(&payload_[collected_], &frame[1], copyLength);
        collected_ += copyLength;
        nextSequence_ = static_cast<uint8_t>((nextSequence_ + 1) & 0x0F);
        lastFrameMs_ = nowMs;

        if (collected_ >= expected_)
        {
            active_ = false;
            return Result::Complete;
        }
        return Result::Continued;
    }

    return Result::Ignored;
}

