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

enum class DiagnosticSessionRequirement : uint8_t
{
    None,
    Default,
    Extended,
};

struct ConfirmedModuleAccess
{
    ModuleRoute route;
    const char* fullName;
    DiagnosticSessionRequirement session;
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

namespace FordPx2Profile
{
// Authoritative Decoding 2000 physical-access profile. Keep this list fixed to
// vehicle-confirmed modules; discovery and diagnostic scans must not add IDs.
constexpr ConfirmedModuleAccess Modules[] = {
    {FordRoutes::Pcm, "Powertrain Control Module", DiagnosticSessionRequirement::None},
    {FordRoutes::Tcm, "Transmission Control Module", DiagnosticSessionRequirement::None},
    {FordRoutes::Bdycm, "Body Control Module", DiagnosticSessionRequirement::Default},
    {FordRoutes::Ipma, "Image Processing Module A", DiagnosticSessionRequirement::None},
    {FordRoutes::Gwm, "Gateway Module", DiagnosticSessionRequirement::Default},
    {FordRoutes::Ipc, "Instrument Panel Cluster", DiagnosticSessionRequirement::Extended},
    {FordRoutes::Sccm, "Steering Column Control Module", DiagnosticSessionRequirement::None},
    {FordRoutes::Acm, "Audio Control Module", DiagnosticSessionRequirement::None},
    {FordRoutes::Pscm, "Power Steering Control Module", DiagnosticSessionRequirement::None},
    {FordRoutes::Rcm, "Restraints Control Module", DiagnosticSessionRequirement::None},
    {FordRoutes::Rtm, "Radio Transceiver Module", DiagnosticSessionRequirement::None},
    {FordRoutes::Abs, "Anti-Lock Brake System", DiagnosticSessionRequirement::None},
    {FordRoutes::Trm, "Trailer Module", DiagnosticSessionRequirement::None},
    {FordRoutes::Fcim, "Front Controls Interface Module", DiagnosticSessionRequirement::None},
};
constexpr size_t ModuleCount = sizeof(Modules) / sizeof(Modules[0]);
static_assert(ModuleCount == 14, "The confirmed PX2 diagnostic profile must remain fixed at 14 modules");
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
    Metric throttlePct;
    Metric engineRunTimeS;
    Metric distanceMilOnKm;
    Metric commandedEgrPct;
    Metric egrErrorPct;
    Metric distanceSinceCodesClearedKm;
    Metric airChargeTempC;
    Metric desiredFuelPressureMpa;
    Metric egt12C;
    Metric egt13C;
    Metric fuelTempC;
    Metric dpfPct;
    Metric ambientC;
    Metric outsideAirC;
    Metric pcmHighResolutionSpeedKph;
    Metric pcmEngagedGear;
    Metric pcmCoolantC;
    Metric pcmRpm;
    Metric pcmSpeedKph;
    Metric pcmIntakeAirC;
    Metric pcmAmbientC;
    Metric pcmFuelRateLph;
    Metric tcmHighResolutionSpeedKph;
    Metric tcmCommandedGear;
    Metric tcmShiftInputRaw;
    Metric tcmOutputShaftRpm;
    Metric tcmAtfC;
    Metric tcmTemperatureSensorVoltageV;
    Metric tcmRangeSelectorRaw;
    Metric tcmRpm;
    Metric tcmSpeedKph;
    Metric tcmSupplyVoltageV;
    Metric odometerKm;
    Metric steeringWheelAngleDeg;
    Metric cornerLampDashDimActive;
    Metric batterySocPct;
    Metric batteryTempC;
    Metric batteryVoltageV;
    Metric batteryCurrentA;
};
