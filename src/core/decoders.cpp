#include "decoders.h"

namespace
{
uint16_t be16(const uint8_t* value)
{
    return static_cast<uint16_t>((static_cast<uint16_t>(value[0]) << 8) | value[1]);
}
}

bool decodeMode01(
    const uint8_t pid,
    const uint8_t* value,
    const size_t valueLength,
    const uint32_t nowMs,
    LiveData& output)
{
    if (!value)
    {
        return false;
    }

    switch (pid)
    {
    case 0x04:
        if (valueLength >= 1) updateMetric(output.engineLoadPct, value[0] * 100.0f / 255.0f, nowMs);
        else return false;
        break;
    case 0x05:
        if (valueLength >= 1) updateMetric(output.coolantC, static_cast<int>(value[0]) - 40.0f, nowMs);
        else return false;
        break;
    case 0x0B:
        if (valueLength >= 1) updateMetric(output.mapKpa, value[0], nowMs);
        else return false;
        break;
    case 0x0C:
        if (valueLength >= 2) updateMetric(output.rpm, be16(value) / 4.0f, nowMs);
        else return false;
        break;
    case 0x0D:
        if (valueLength >= 1) updateMetric(output.speedKph, value[0], nowMs);
        else return false;
        break;
    case 0x0F:
        if (valueLength >= 1) updateMetric(output.intakeAirC, static_cast<int>(value[0]) - 40.0f, nowMs);
        else return false;
        break;
    case 0x10:
        if (valueLength >= 2) updateMetric(output.mafGps, be16(value) / 100.0f, nowMs);
        else return false;
        break;
    case 0x2F:
        if (valueLength >= 1) updateMetric(output.fuelLevelPct, value[0] * 100.0f / 255.0f, nowMs);
        else return false;
        break;
    case 0x33:
        if (valueLength >= 1) updateMetric(output.baroKpa, value[0], nowMs);
        else return false;
        break;
    case 0x42:
        if (valueLength >= 2) updateMetric(output.moduleVoltageV, be16(value) / 1000.0f, nowMs);
        else return false;
        break;
    case 0x49:
        if (valueLength >= 1) updateMetric(output.throttlePct, value[0] * 100.0f / 255.0f, nowMs);
        else return false;
        break;
    case 0x59:
        if (valueLength >= 2) updateMetric(output.fuelRailPressureMpa, be16(value) / 100.0f, nowMs);
        else return false;
        break;
    case 0x5C:
        if (valueLength >= 1) updateMetric(output.oilTempC, static_cast<int>(value[0]) - 40.0f, nowMs);
        else return false;
        break;
    case 0x5E:
        if (valueLength >= 2) updateMetric(output.fuelRateLph, be16(value) * 0.05f, nowMs);
        else return false;
        break;
    default:
        return false;
    }

    const float ambient = metricFresh(output.baroKpa, nowMs, 7000) ? output.baroKpa.value : 101.3f;
    if (metricFresh(output.mapKpa, nowMs, 2500))
    {
        updateMetric(output.boostKpa, output.mapKpa.value > ambient ? output.mapKpa.value - ambient : 0.0f, nowMs);
    }
    return true;
}

bool decodeFordDid(
    const uint32_t responseId,
    const uint16_t did,
    const uint8_t* value,
    const size_t valueLength,
    const uint32_t nowMs,
    LiveData& output)
{
    if (!value)
    {
        return false;
    }

    if (responseId == 0x7E9 && did == 0x1E1C && valueLength >= 2)
        updateMetric(output.atfRaw, be16(value), nowMs);
    else if (responseId == 0x7E8 && did == 0x051C && valueLength >= 1)
        updateMetric(output.airChargeTempC, static_cast<int>(value[0]) - 40.0f, nowMs);
    else if (responseId == 0x7E8 && did == 0x03DC && valueLength >= 2)
        updateMetric(output.desiredFuelPressureMpa, be16(value) / 100.0f, nowMs);
    else if (responseId == 0x7E8 && did == 0x03F6 && valueLength >= 1)
        updateMetric(output.egt12C, value[0] * 5.0f, nowMs);
    else if (responseId == 0x7E8 && did == 0x03F5 && valueLength >= 1)
        updateMetric(output.egt13C, value[0] * 5.0f, nowMs);
    else if (responseId == 0x7E8 && did == 0x0522 && valueLength >= 1)
        updateMetric(output.fuelTempC, static_cast<int>(value[0]) - 40.0f, nowMs);
    else if (responseId == 0x7E8 && did == 0x0579 && valueLength >= 2)
        updateMetric(output.dpfPct, value[1], nowMs);
    else if (responseId == 0x7E8 && did == 0xDD05 && valueLength >= 1)
        updateMetric(output.ambientC, static_cast<int>(value[0]) - 40.0f, nowMs);
    else if (responseId == 0x7E8 && did == FordTestDids::PcmSupplyVoltage && valueLength >= 2)
        updateMetric(output.pcmSupplyVoltageV, be16(value) / 1000.0f, nowMs);
    else if (responseId == 0x728 && did == 0x404C && valueLength >= 3)
    {
        const uint32_t raw = (static_cast<uint32_t>(value[0]) << 16) |
                             (static_cast<uint32_t>(value[1]) << 8) |
                             value[2];
        updateMetric(output.odometerKm, raw / 10.0f, nowMs);
    }
    else if (responseId == 0x72E && did == 0x4028 && valueLength >= 1)
        updateMetric(output.batterySocPct, value[0], nowMs);
    else if (responseId == 0x72E && did == 0x4029 && valueLength >= 1)
        updateMetric(output.batteryTempC, static_cast<int>(value[0]) - 40.0f, nowMs);
    else if (responseId == 0x72E && did == 0x402A && valueLength >= 1)
        updateMetric(output.batteryVoltageV, value[0] / 20.0f + 6.0f, nowMs);
    else if (responseId == 0x72E && did == 0x402B && valueLength >= 1)
        updateMetric(output.batteryCurrentA, static_cast<int>(value[0]) - 127.0f, nowMs);
    else
    {
        if (responseId != 0x7E8 || valueLength < 1)
        {
            return false;
        }
        for (size_t index = 0; index < FordTestDids::PcmRawCount; ++index)
        {
            if (did != FordTestDids::PcmRaw[index])
            {
                continue;
            }
            const uint16_t raw = valueLength >= 2 ? be16(value) : value[0];
            updateMetric(output.pcmTestRaw[index], raw, nowMs);
            return true;
        }
        return false;
    }

    return true;
}
