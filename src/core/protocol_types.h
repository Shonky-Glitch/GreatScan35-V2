#pragma once

#include <cstddef>
#include <cstdint>

enum class CanBus : uint8_t
{
    Can1 = 0,
    Can2 = 1,
};

struct ModuleRoute
{
    CanBus bus;
    uint32_t requestId;
    uint32_t responseId;
    const char* name;
};

namespace FordRoutes
{
constexpr ModuleRoute Pcm{CanBus::Can1, 0x7E0, 0x7E8, "PCM"};
constexpr ModuleRoute Tcm{CanBus::Can1, 0x7E1, 0x7E9, "TCM"};
constexpr ModuleRoute Bdycm{CanBus::Can1, 0x726, 0x72E, "BdyCM"};

constexpr ModuleRoute Ipma{CanBus::Can2, 0x706, 0x70E, "IPMA"};
constexpr ModuleRoute Gwm{CanBus::Can2, 0x716, 0x71E, "GWM"};
constexpr ModuleRoute Ipc{CanBus::Can2, 0x720, 0x728, "IPC"};
constexpr ModuleRoute Sccm{CanBus::Can2, 0x724, 0x72C, "SCCM"};
constexpr ModuleRoute Acm{CanBus::Can2, 0x727, 0x72F, "ACM"};
constexpr ModuleRoute Pscm{CanBus::Can2, 0x730, 0x738, "PSCM"};
constexpr ModuleRoute Rcm{CanBus::Can2, 0x737, 0x73F, "RCM"};
constexpr ModuleRoute Rtm{CanBus::Can2, 0x751, 0x759, "RTM"};
constexpr ModuleRoute Abs{CanBus::Can2, 0x760, 0x768, "ABS"};
constexpr ModuleRoute Trm{CanBus::Can2, 0x791, 0x799, "TRM"};
constexpr ModuleRoute Fcim{CanBus::Can2, 0x7A7, 0x7AF, "FCIM"};
}

namespace FordTestDids
{
constexpr uint16_t PcmSupplyVoltage = 0xF442;
constexpr uint16_t PcmRaw[] = {
    0xF433,
    0xF43C,
    0x033C,
    0x035A,
    0x03BA,
    0x0914,
    0x0915,
    0x9800,
};
constexpr size_t PcmRawCount = sizeof(PcmRaw) / sizeof(PcmRaw[0]);
}

struct Metric
{
    float value = 0.0f;
    uint32_t updatedMs = 0;
    bool valid = false;
};

inline void updateMetric(Metric& metric, const float value, const uint32_t nowMs)
{
    metric.value = value;
    metric.updatedMs = nowMs;
    metric.valid = true;
}

inline bool metricFresh(const Metric& metric, const uint32_t nowMs, const uint32_t staleMs)
{
    return metric.valid && static_cast<uint32_t>(nowMs - metric.updatedMs) <= staleMs;
}

struct LiveData
{
    Metric rpm;
    Metric speedKph;
    Metric mapKpa;
    Metric baroKpa;
    Metric boostKpa;
    Metric coolantC;
    Metric intakeAirC;
    Metric engineLoadPct;
    Metric mafGps;
    Metric fuelLevelPct;
    Metric moduleVoltageV;
    Metric fuelRateLph;
    Metric fuelRailPressureMpa;
    Metric oilTempC;
    Metric throttlePct;
    Metric atfRaw;
    Metric airChargeTempC;
    Metric desiredFuelPressureMpa;
    Metric egt12C;
    Metric egt13C;
    Metric fuelTempC;
    Metric dpfPct;
    Metric ambientC;
    Metric pcmSupplyVoltageV;
    Metric pcmTestRaw[FordTestDids::PcmRawCount];
    Metric odometerKm;
    Metric batterySocPct;
    Metric batteryTempC;
    Metric batteryVoltageV;
    Metric batteryCurrentA;
};
