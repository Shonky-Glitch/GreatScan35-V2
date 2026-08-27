#pragma once

#include <cstddef>
#include <cstdint>

enum class FunctionalDidResponse : uint8_t
{
    None,
    PositiveSingleFrame,
    PositiveFirstFrame,
    Negative,
};

inline FunctionalDidResponse classifyFunctionalDidResponse(
    const uint8_t* frame,
    const size_t frameLength,
    const uint16_t did)
{
    if (!frame || frameLength < 4)
    {
        return FunctionalDidResponse::None;
    }

    const uint8_t frameType = frame[0] >> 4;
    size_t serviceIndex = 0;
    if (frameType == 0x0)
    {
        const size_t payloadLength = frame[0] & 0x0F;
        if (payloadLength < 3 || payloadLength + 1 > frameLength)
        {
            return FunctionalDidResponse::None;
        }
        serviceIndex = 1;
    }
    else if (frameType == 0x1)
    {
        if (frameLength < 5)
        {
            return FunctionalDidResponse::None;
        }
        const size_t payloadLength = (static_cast<size_t>(frame[0] & 0x0F) << 8) | frame[1];
        if (payloadLength < 3)
        {
            return FunctionalDidResponse::None;
        }
        serviceIndex = 2;
    }
    else
    {
        return FunctionalDidResponse::None;
    }

    const uint8_t service = frame[serviceIndex];
    if (service == 0x62 && serviceIndex + 2 < frameLength &&
        frame[serviceIndex + 1] == static_cast<uint8_t>(did >> 8) &&
        frame[serviceIndex + 2] == static_cast<uint8_t>(did & 0xFF))
    {
        return frameType == 0x1
                   ? FunctionalDidResponse::PositiveFirstFrame
                   : FunctionalDidResponse::PositiveSingleFrame;
    }

    if (service == 0x7F && serviceIndex + 1 < frameLength && frame[serviceIndex + 1] == 0x22)
    {
        return FunctionalDidResponse::Negative;
    }

    return FunctionalDidResponse::None;
}
