#include "decoders.h"

namespace
{
uint16_t be16(const uint8_t* value)
{
    return static_cast<uint16_t>((static_cast<uint16_t>(value[0]) << 8) | value[1]);
}

uint32_t be24(const uint8_t* value)
{
    return (static_cast<uint32_t>(value[0]) << 16) |
           (static_cast<uint32_t>(value[1]) << 8) |
           value[2];
}

uint32_t be32(const uint8_t* value)
{
    return (static_cast<uint32_t>(value[0]) << 24) |
           (static_cast<uint32_t>(value[1]) << 16) |
           (static_cast<uint32_t>(value[2]) << 8) |
           value[3];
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
    case 0x11:
        if (valueLength >= 1) updateMetric(output.throttlePct, value[0] * 100.0f / 255.0f, nowMs);
        else return false;
        break;
    case 0x1F:
        if (valueLength >= 2) updateMetric(output.engineRunTimeS, be16(value), nowMs);
        else return false;
        break;
    case 0x21:
        if (valueLength >= 2) updateMetric(output.distanceMilOnKm, be16(value), nowMs);
        else return false;
        break;
    case 0x2C:
        if (valueLength >= 1) updateMetric(output.commandedEgrPct, value[0] * 100.0f / 255.0f, nowMs);
        else return false;
        break;
    case 0x2D:
        if (valueLength >= 1) updateMetric(output.egrErrorPct, (static_cast<int>(value[0]) - 128) * 100.0f / 128.0f, nowMs);
        else return false;
        break;
    case 0x59:
        if (valueLength >= 2) updateMetric(output.fuelRailPressureMpa, be16(value) / 100.0f, nowMs);
        else return false;
        break;
    case 0x31:
        if (valueLength >= 2) updateMetric(output.distanceSinceCodesClearedKm, be16(value), nowMs);
        else return false;
        break;
    case 0x46:
        if (valueLength >= 1) updateMetric(output.ambientC, static_cast<int>(value[0]) - 40.0f, nowMs);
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
    if ((pid == 0x0B || pid == 0x33) && metricFresh(output.mapKpa, nowMs, 2500))
    {
        // Boost is only as recent as the pressure sample, even if BARO or an
        // unrelated PID arrives later. Never freshen a held MAP reading.
        updateMetric(output.boostKpa, output.mapKpa.value > ambient ? output.mapKpa.value - ambient : 0.0f, output.mapKpa.updatedMs);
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

    if (responseId == FordRoutes::Pcm.responseId && did == 0x03DC && valueLength >= 2)
        updateMetric(output.desiredFuelPressureMpa, be16(value) / 100.0f, nowMs);
    else if (responseId == FordRoutes::Pcm.responseId && did == 0x03F5 && valueLength >= 1)
        updateMetric(output.egt13C, value[0] * 5.0f, nowMs);
    else if (responseId == FordRoutes::Pcm.responseId && did == 0x03F6 && valueLength >= 1)
        updateMetric(output.egt12C, value[0] * 5.0f, nowMs);
    else if (responseId == FordRoutes::Pcm.responseId && did == 0x051C && valueLength >= 1)
        updateMetric(output.airChargeTempC, static_cast<int>(value[0]) - 40.0f, nowMs);
    else if (responseId == FordRoutes::Pcm.responseId && did == 0x0522 && valueLength >= 1)
        updateMetric(output.fuelTempC, static_cast<int>(value[0]) - 40.0f, nowMs);
    else if (responseId == FordRoutes::Pcm.responseId && did == 0x0579 && valueLength >= 2)
        updateMetric(output.dpfPct, value[1], nowMs);
    else if (responseId == FordRoutes::Pcm.responseId && did == 0x1505 && valueLength >= 2)
        updateMetric(output.pcmHighResolutionSpeedKph, be16(value) / 128.0f, nowMs);
    else if (responseId == FordRoutes::Pcm.responseId && did == 0x1E1F && valueLength >= 1)
        updateMetric(output.pcmEngagedGear, value[0], nowMs);
    else if (responseId == FordRoutes::Pcm.responseId && did == 0xDD05 && valueLength >= 1)
        updateMetric(output.outsideAirC, static_cast<int>(value[0]) - 40.0f, nowMs);
    else if (responseId == FordRoutes::Pcm.responseId && did == 0xF405 && valueLength >= 1)
        updateMetric(output.pcmCoolantC, static_cast<int>(value[0]) - 40.0f, nowMs);
    else if (responseId == FordRoutes::Pcm.responseId && did == 0xF40C && valueLength >= 2)
        updateMetric(output.pcmRpm, be16(value) / 4.0f, nowMs);
    else if (responseId == FordRoutes::Pcm.responseId && did == 0xF40D && valueLength >= 1)
        updateMetric(output.pcmSpeedKph, value[0], nowMs);
    else if (responseId == FordRoutes::Pcm.responseId && did == 0xF40F && valueLength >= 1)
        updateMetric(output.pcmIntakeAirC, static_cast<int>(value[0]) - 40.0f, nowMs);
    else if (responseId == FordRoutes::Pcm.responseId && did == 0xF446 && valueLength >= 1)
        updateMetric(output.pcmAmbientC, static_cast<int>(value[0]) - 40.0f, nowMs);
    else if (responseId == FordRoutes::Pcm.responseId && did == 0xF45E && valueLength >= 2)
        updateMetric(output.pcmFuelRateLph, be16(value) / 20.0f, nowMs);
    else if (responseId == FordRoutes::Tcm.responseId && did == 0x1505 && valueLength >= 2)
        updateMetric(output.tcmHighResolutionSpeedKph, be16(value) / 128.0f, nowMs);
    else if (responseId == FordRoutes::Tcm.responseId && did == 0x1E12 && valueLength >= 1)
        updateMetric(output.tcmCommandedGear, value[0], nowMs);
    else if (responseId == FordRoutes::Tcm.responseId && did == 0x1E18 && valueLength >= 4)
        updateMetric(output.tcmShiftInputRaw, static_cast<float>(be32(value)), nowMs);
    else if (responseId == FordRoutes::Tcm.responseId && did == 0x1E1B && valueLength >= 2)
        updateMetric(output.tcmOutputShaftRpm, be16(value) / 4.0f, nowMs);
    else if (responseId == FordRoutes::Tcm.responseId && did == 0x1E1C && valueLength >= 2)
        updateMetric(output.tcmAtfC, static_cast<float>(be16(value)) * 5.0f / 72.0f - 17.0f, nowMs);
    else if (responseId == FordRoutes::Tcm.responseId && did == 0x1E1D && valueLength >= 2)
        updateMetric(output.tcmTemperatureSensorVoltageV, be16(value) / 1000.0f, nowMs);
    else if (responseId == FordRoutes::Tcm.responseId && did == 0x1E23 && valueLength >= 1)
        updateMetric(output.tcmRangeSelectorRaw, value[0], nowMs);
    else if (responseId == FordRoutes::Tcm.responseId && did == 0xF40C && valueLength >= 2)
        updateMetric(output.tcmRpm, be16(value) / 4.0f, nowMs);
    else if (responseId == FordRoutes::Tcm.responseId && did == 0xF40D && valueLength >= 1)
        updateMetric(output.tcmSpeedKph, value[0], nowMs);
    else if (responseId == FordRoutes::Tcm.responseId && did == 0xF442 && valueLength >= 2)
        updateMetric(output.tcmSupplyVoltageV, be16(value) / 1000.0f, nowMs);
    else if (responseId == FordRoutes::Ipc.responseId && did == 0x404C && valueLength >= 3)
        updateMetric(output.odometerKm, be24(value) / 10.0f, nowMs);
    else if (responseId == FordRoutes::Ipc.responseId && did == 0x61A5 && valueLength >= 4)
        updateMetric(output.cornerLampDashDimActive, (be32(value) & 0x00800000U) != 0U ? 1.0f : 0.0f, nowMs);
    else if (responseId == FordRoutes::Pscm.responseId && did == 0x3302 && valueLength >= 2)
        updateMetric(output.steeringWheelAngleDeg, be16(value) / 10.0f - 780.0f, nowMs);
    else if (responseId == FordRoutes::Bdycm.responseId && did == 0x4028 && valueLength >= 1)
        updateMetric(output.batterySocPct, value[0], nowMs);
    else if (responseId == FordRoutes::Bdycm.responseId && did == 0x4029 && valueLength >= 1)
        updateMetric(output.batteryTempC, static_cast<int>(value[0]) - 40.0f, nowMs);
    else if (responseId == FordRoutes::Bdycm.responseId && did == 0x402A && valueLength >= 1)
        updateMetric(output.batteryVoltageV, value[0] / 20.0f + 6.0f, nowMs);
    else if (responseId == FordRoutes::Bdycm.responseId && did == 0x402B && valueLength >= 1)
        updateMetric(output.batteryCurrentA, static_cast<int>(value[0]) - 127.0f, nowMs);
    else
        return false;

    return true;
}
