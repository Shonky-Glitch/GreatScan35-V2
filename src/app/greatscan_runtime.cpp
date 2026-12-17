#include "greatscan_runtime.h"

#include <Arduino.h>
#include <Preferences.h>
#include <ctime>
#include <memory>
#include <new>
#include <esp_system.h>
#include <SPI.h>
#include <driver/twai.h>
#include <mcp2515.h>

#include <project_config.h>

#include "../core/decoders.h"
#include "../core/dtc.h"
#include "../core/dtc_database.h"
#include "../core/dtc_baseline.h"
#include "../core/obd_dtc.h"
#include "../core/diagnostic_trace.h"
#include "../core/functional_discovery.h"
#include "../core/isotp.h"
#include "../core/protocol_types.h"
#include "../core/poll_scheduler.h"
#include "../core/trip_computer.h"
#include "../core/fuel_calibration.h"
#include "../network/web_dashboard.h"
#include "../network/espnow_telemetry.h"
#include "../battery/century_monitor.h"

namespace
{
enum class RequestKind : uint8_t
{
    None,
    Session,
    TesterPresent,
    Mode01,
    ReadDid,
    ReadDtc,
};

struct BusState
{
    bool started = false;
    uint32_t lastRxMs = 0;
    uint32_t lastTxMs = 0;
    uint32_t txErrors = 0;
    uint32_t timeouts = 0;
};

struct SessionState
{
    ModuleRoute route;
    uint8_t subfunction;
    bool active = false;
    uint32_t lastAttemptMs = 0;
    uint32_t lastTesterPresentMs = 0;

    SessionState(const ModuleRoute& moduleRoute, const uint8_t sessionSubfunction)
        : route(moduleRoute),
          subfunction(sessionSubfunction)
    {
    }
};

struct PollItem
{
    RequestKind kind;
    ModuleRoute route;
    uint16_t code;
    uint32_t periodMs;
    int8_t requiredSession;
    bool priority;
    uint32_t lastRequestMs = 0;

    PollItem(
        const RequestKind requestKind,
        const ModuleRoute& moduleRoute,
        const uint16_t requestCode,
        const uint32_t requestPeriodMs,
        const int8_t sessionIndex,
        const bool prioritize = false)
        : kind(requestKind),
          route(moduleRoute),
          code(requestCode),
          periodMs(requestPeriodMs),
          requiredSession(sessionIndex),
          priority(prioritize)
    {
    }
};

struct PendingRequest
{
    bool active = false;
    RequestKind kind = RequestKind::None;
    ModuleRoute route{};
    uint16_t code = 0;
    int8_t sessionIndex = -1;
    uint32_t sentMs = 0;
    uint32_t startedMs = 0;
    bool responsePending = false;
};

enum class DtcScanPhase : uint8_t
{
    NotScanned,
    Scanning,
    Complete,
};

enum class DtcModuleState : uint8_t
{
    NotScanned,
    Scanning,
    NoDtcs,
    DtcsPresent,
    NoResponse,
    Error,
};

enum class DtcModuleError : uint8_t
{
    None,
    NegativeResponse,
    MalformedResponse,
    TransmitFailed,
    AccessTimeout,
    ResponsePendingTimeout,
    TransportTimeout,
    Overflow,
    Cancelled,
};

struct DtcModuleResult
{
    DtcModuleState state = DtcModuleState::NotScanned;
    DtcModuleError error = DtcModuleError::None;
    uint8_t negativeResponseCode = 0;
    DtcReport report{};
    uint32_t completedMs = 0;
};

struct DtcScanState
{
    DtcScanPhase phase = DtcScanPhase::NotScanned;
    size_t currentIndex = 0;
    size_t completed = 0;
    uint32_t currentStartedMs = 0;
};

constexpr size_t busIndex(const CanBus bus)
{
    return bus == CanBus::Can1 ? 0U : 1U;
}

constexpr size_t kGwmSessionIndex = 0U;
constexpr size_t kIpcSessionIndex = 1U;
constexpr size_t kBdycmSessionIndex = 2U;

SessionState sessions[] = {
    {FordRoutes::Gwm, 0x01},
    {FordRoutes::Ipc, 0x03},
    {FordRoutes::Bdycm, 0x01},
};

PollItem pollItems[] = {
    {RequestKind::Mode01, FordRoutes::Pcm, 0x0C, 250, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x0D, 1000, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x0B, ProjectConfig::kBoostPollMs, -1, true},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x05, 1500, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x04, 1200, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x0F, 2500, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x10, 1500, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x11, 1200, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x1F, 5000, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x21, 10000, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x2C, 2000, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x2D, 2500, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x2F, 1000, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x31, 10000, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x33, 5000, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x42, 3000, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x46, 5000, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x59, 1200, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x5E, 1000, -1},

    {RequestKind::ReadDid, FordRoutes::Pcm, 0x03DC, 1200, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0x03F5, 1000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0x03F6, 1000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0x051C, 2000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0x0522, 3000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0x0579, 2500, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0x1505, 250, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0x1E1F, 400, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0xDD05, 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0xF405, 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0xF40C, 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0xF40D, 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0xF40F, 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0xF446, 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0xF45E, 3000, -1},

    {RequestKind::ReadDid, FordRoutes::Tcm, 0x1505, 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Tcm, 0x1E12, 500, -1},
    {RequestKind::ReadDid, FordRoutes::Tcm, 0x1E18, 250, -1},
    {RequestKind::ReadDid, FordRoutes::Tcm, 0x1E1B, 500, -1},
    {RequestKind::ReadDid, FordRoutes::Tcm, 0x1E1C, 1500, -1},
    {RequestKind::ReadDid, FordRoutes::Tcm, 0x1E1D, 2500, -1},
    {RequestKind::ReadDid, FordRoutes::Tcm, 0x1E23, 500, -1},
    {RequestKind::ReadDid, FordRoutes::Tcm, 0xF40C, 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Tcm, 0xF40D, 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Tcm, 0xF442, 5000, -1},

    {RequestKind::ReadDid, FordRoutes::Gwm, 0x0202, 5000, static_cast<int8_t>(kGwmSessionIndex)},
    {RequestKind::ReadDid, FordRoutes::Ipc, 0x0202, 5000, static_cast<int8_t>(kIpcSessionIndex)},
    {RequestKind::ReadDid, FordRoutes::Ipc, 0x404C, 5000, static_cast<int8_t>(kIpcSessionIndex)},
    {RequestKind::ReadDid, FordRoutes::Ipc, 0x61A5, 1000, static_cast<int8_t>(kIpcSessionIndex)},
    {RequestKind::ReadDid, FordRoutes::Pscm, 0x3302, 250, -1},
    {RequestKind::ReadDid, FordRoutes::Bdycm, 0x4028, 3000, static_cast<int8_t>(kBdycmSessionIndex)},
    {RequestKind::ReadDid, FordRoutes::Bdycm, 0x4029, 4000, static_cast<int8_t>(kBdycmSessionIndex)},
    {RequestKind::ReadDid, FordRoutes::Bdycm, 0x402A, 1500, static_cast<int8_t>(kBdycmSessionIndex)},
    {RequestKind::ReadDid, FordRoutes::Bdycm, 0x402B, 2000, static_cast<int8_t>(kBdycmSessionIndex)},
};

MCP2515 can2Controller(ProjectConfig::kCan2CsPin, ProjectConfig::kCan2SpiClockHz);
BusState buses[2];
PendingRequest pending[2];
IsoTpReassembler isoTp[2];
LiveData liveData;
VehicleProfile::Mode vehicleMode = VehicleProfile::Ranger;
bool can2SpiReady = false;
WebDashboard dashboard;
TripComputer tripComputer;
FuelCalibration::Meter fuelCalibration;
bool fuelCalibrationDirty=false;
uint32_t lastFuelTickMs=0;
Preferences tripPreferences;
uint32_t can2ReceivedFrameCount = 0;
uint32_t lastCan2CountLogMs = 0;
uint32_t lastTripSaveMs = 0;
PollScheduler pollSchedulers[2];
bool tripPreferencesReady = false;
bool lastTripEngineRunning = false;
DtcModuleResult dtcResults[FordPx2Profile::ModuleCount];
DtcScanState dtcScan;
ObdDtc::Reader obdReader;
ObdVin::Reader vinReader;
DiagnosticTrace diagnosticTrace;
const char* diagnosticTraceKind = "none";
bool diagnosticExportActive = false;
uint32_t diagnosticResumeMs = 0;
bool diagnosticCooldown = false;
DtcScanContext dtcContext;
DtcScanContext obdContext;
const char* dtcSaveMessage = "No completed scan to save";
bool dtcSavePending = false;
void saveDtcBaseline();
static_assert(IsoTpReassembler::kCapacity == DtcProtocol::kMaxRawResponse, "DTC storage must cover transport capacity");

constexpr uint32_t kStoredTripMagic = 0x47535441U;

struct StoredTripA
{
    uint32_t magic = kStoredTripMagic;
    TripAccumulator trip{};
};
struct StoredFuelCalibration {
    uint32_t magic=0x47534643;
    FuelCalibration::State state;
    uint32_t checksum=0;
};
bool saveFuelCalibration(const FuelCalibration::State& state) {
    if(!FuelCalibration::valid(state)) return false;
    Preferences preferences;if(!preferences.begin("greatscan-fuel",false)) return false;
    StoredFuelCalibration stored;stored.state=state;
    stored.checksum=Telemetry::crc32(&stored,offsetof(StoredFuelCalibration,checksum));
    const bool saved=preferences.putBytes("calibration",&stored,sizeof(stored))==sizeof(stored);
    preferences.end();return saved;
}
void loadFuelCalibration() {
    Preferences preferences;if(!preferences.begin("greatscan-fuel",false)) return;
    StoredFuelCalibration stored;
    if(preferences.getBytesLength("calibration")==sizeof(stored) && preferences.getBytes("calibration",&stored,sizeof(stored))==sizeof(stored) &&
       stored.magic==0x47534643 && stored.checksum==Telemetry::crc32(&stored,offsetof(StoredFuelCalibration,checksum))) fuelCalibration.restore(stored.state);
    preferences.end();
    Serial.printf("[FUEL] correction=%.3fx tracking=%u raw_since_full=%.2f L\n",fuelCalibration.state().factor,fuelCalibration.state().tracking,fuelCalibration.state().rawSinceFullL);
}

enum class Can2DiscoveryPhase : uint8_t
{
    Inactive,
    SendC104Burst,
    ListenC104Burst,
    WaitAfterC104Burst,
    SendC104Fourth,
    ListenC104Fourth,
    WaitBeforeDiscovery,
    SendFunctionalDiscovery,
    ListenFunctionalDiscovery,
    Complete,
    RetryDelay,
};

Can2DiscoveryPhase can2DiscoveryPhase = Can2DiscoveryPhase::Inactive;
bool can2GwmPresent = false;
bool can2IpcPresent = false;
uint32_t can2DiscoveryNotBeforeMs = 0;
uint32_t can2NextMissingProbeMs = 0;
uint32_t can2GwmLastMatchedResponseMs = 0;
uint32_t can2IpcLastMatchedResponseMs = 0;
uint8_t can2C104BurstCount = 0;

enum class BdycmWakePhase : uint8_t
{
    Start,
    WaitForFourth,
    WaitForSession,
    Complete,
};

BdycmWakePhase bdycmWakePhase = BdycmWakePhase::Start;
uint32_t bdycmWakeDeadlineMs = 0;
bool bdycmAccessReady = false;

bool dtcScanActive()
{
    return dtcScan.phase == DtcScanPhase::Scanning && dtcScan.currentIndex < FordPx2Profile::ModuleCount;
}

int8_t dtcSessionIndex(const ConfirmedModuleAccess& module)
{
    if (module.session == DiagnosticSessionRequirement::None)
    {
        return -1;
    }
    if (module.route.requestId == FordRoutes::Gwm.requestId)
    {
        return static_cast<int8_t>(kGwmSessionIndex);
    }
    if (module.route.requestId == FordRoutes::Ipc.requestId)
    {
        return static_cast<int8_t>(kIpcSessionIndex);
    }
    if (module.route.requestId == FordRoutes::Bdycm.requestId)
    {
        return static_cast<int8_t>(kBdycmSessionIndex);
    }
    return -2;
}

void finishCurrentDtcModule(
    const DtcModuleState state,
    const DtcModuleError error,
    const uint8_t negativeResponseCode,
    const uint32_t nowMs)
{
    if (!dtcScanActive())
    {
        return;
    }

    DtcModuleResult& result = dtcResults[dtcScan.currentIndex];
    result.completedMs = nowMs;
    result.state = state;
    result.error = error;
    result.negativeResponseCode = negativeResponseCode;
    const ConfirmedModuleAccess& module = FordPx2Profile::Modules[dtcScan.currentIndex];
    Serial.printf("[DTC READ] %s complete state=%u count=%u\n",
                  module.route.name,
                  static_cast<unsigned int>(state),
                  static_cast<unsigned int>(result.report.reportedCount));

    ++dtcScan.currentIndex;
    dtcScan.completed = dtcScan.currentIndex;
    if (dtcScan.currentIndex >= FordPx2Profile::ModuleCount)
    {
        dtcScan.phase = DtcScanPhase::Complete;
        dtcSavePending = true;
        diagnosticTrace.stop();
        Serial.println("[DTC READ] fixed 14-module PX2 scan complete");
        return;
    }

    dtcResults[dtcScan.currentIndex].state = DtcModuleState::Scanning;
    dtcScan.currentStartedMs = nowMs;
}

void captureDiagnosticContext(DtcScanContext& context)
{
    context = {};
    context.startedMs = millis();
    std::snprintf(context.sessionId, sizeof(context.sessionId), "%08lx%08lx%08lx%08lx",
        static_cast<unsigned long>(esp_random()), static_cast<unsigned long>(esp_random()),
        static_cast<unsigned long>(esp_random()), static_cast<unsigned long>(esp_random()));
    const time_t wallTime = time(nullptr);
    context.epochSeconds = wallTime >= 1577836800 ? wallTime : 0;
    context.rpmAvailable = metricFresh(liveData.rpm, millis(), ProjectConfig::kLiveMetricStaleMs);
    context.rpm = liveData.rpm.value;
    context.odometerAvailable = metricFresh(liveData.odometerKm, millis(), ProjectConfig::kSlowMetricStaleMs);
    context.odometerKm = liveData.odometerKm.value;
    for (size_t i = 0; i < 2; ++i) {
        context.canStarted[i] = buses[i].started;
        context.canLastRxMs[i] = buses[i].lastRxMs;
        context.canTxErrors[i] = buses[i].txErrors;
        context.canTimeouts[i] = buses[i].timeouts;
    }
}

bool startDtcScanFromDashboard()
{
    if (vehicleMode != VehicleProfile::Ranger) return false;
    if (dtcScanActive() || obdReader.active() || vinReader.active() || diagnosticExportActive || diagnosticCooldown)
    {
        return false;
    }

    for (size_t index = 0; index < FordPx2Profile::ModuleCount; ++index)
    {
        dtcResults[index] = {};
    }
    captureDiagnosticContext(dtcContext);
    dtcSaveMessage = "Scan in progress; previous baseline retained";
    dtcScan = {};
    dtcScan.phase = DtcScanPhase::Scanning;
    dtcScan.currentStartedMs = millis();
    dtcResults[0].state = DtcModuleState::Scanning;
    diagnosticTrace.start(millis());
    diagnosticTraceKind = "ford";
    Serial.println("[DTC READ] starting read-only PX2 scan: UDS 19 02 8F");
    return true;
}

bool sendRaw(const CanBus bus, const uint32_t canId, const uint8_t* data, const size_t length)
{
    if (!VehicleProfile::allowsFrame(vehicleMode,obdReader.active() || vinReader.active(),static_cast<uint8_t>(bus),canId,data,length)) return false;
    if (!data || length > 8 || !buses[busIndex(bus)].started)
    {
        return false;
    }

    bool sent = false;
    if (bus == CanBus::Can1)
    {
        twai_message_t frame{};
        frame.identifier = canId;
        frame.data_length_code = static_cast<uint8_t>(length);
        memcpy(frame.data, data, length);
        sent = twai_transmit(&frame, pdMS_TO_TICKS(20)) == ESP_OK;
    }
    else
    {
        can_frame frame{};
        frame.can_id = canId;
        frame.can_dlc = static_cast<uint8_t>(length);
        memcpy(frame.data, data, length);
        const MCP2515::ERROR result = can2Controller.sendMessage(&frame);
        sent = result == MCP2515::ERROR_OK;
        Serial.printf("[CAN2 TX] ID %03lX result=%d %s\n",
                      static_cast<unsigned long>(canId), static_cast<int>(result), sent ? "OK" : "FAILED");
    }

    BusState& state = buses[busIndex(bus)];
    if (sent)
    {
        state.lastTxMs = millis();
    }
    else
    {
        ++state.txErrors;
    }
    diagnosticTrace.add(millis(), bus == CanBus::Can1 ? 1 : 2,
        sent ? DiagnosticTrace::Direction::Tx : DiagnosticTrace::Direction::TxFailed, canId, data, length);
    return sent;
}

bool sendObdFrame(void*, uint32_t id, const uint8_t* data, size_t length)
{
    return sendRaw(CanBus::Can1, id, data, length);
}

bool startObdScan()
{
    if (dtcScanActive() || obdReader.active() || vinReader.active() || diagnosticExportActive || diagnosticCooldown || !buses[0].started)
        return false;
    if (!obdReader.start(millis())) return false;
    captureDiagnosticContext(obdContext);
    diagnosticTrace.start(millis());
    diagnosticTraceKind = "obd";
    Serial.println("[DTC OBD] queued CAN1 modes 03/07/0A; read only");
    return true;
}

bool startVinRead()
{
    if (dtcScanActive() || obdReader.active() || vinReader.active() || diagnosticExportActive || diagnosticCooldown || !buses[0].started) return false;
    if (!vinReader.start(millis())) return false;
    diagnosticTrace.start(millis());diagnosticTraceKind="vin";
    Serial.println("[VIN] queued read-only OBD 09 02");return true;
}

void tickBdycmWake(const uint32_t nowMs)
{
    if (vehicleMode != VehicleProfile::Ranger) return;
    if (!buses[0].started || bdycmWakePhase == BdycmWakePhase::Complete)
    {
        return;
    }

    const uint8_t wake[8] = {0x03, 0x22, 0xC1, 0x04, 0, 0, 0, 0};
    if (bdycmWakePhase == BdycmWakePhase::Start)
    {
        sendRaw(CanBus::Can1, 0x7DF, wake, sizeof(wake));
        sendRaw(CanBus::Can1, 0x7DF, wake, sizeof(wake));
        sendRaw(CanBus::Can1, 0x7DF, wake, sizeof(wake));
        bdycmWakeDeadlineMs = nowMs + 1450U;
        bdycmWakePhase = BdycmWakePhase::WaitForFourth;
        Serial.println("[BDYCM WAKE] initial 7DF 22 C104 burst sent");
        return;
    }

    if (static_cast<int32_t>(nowMs - bdycmWakeDeadlineMs) < 0)
    {
        return;
    }

    if (bdycmWakePhase == BdycmWakePhase::WaitForFourth)
    {
        sendRaw(CanBus::Can1, 0x7DF, wake, sizeof(wake));
        bdycmWakeDeadlineMs = nowMs + 2160U;
        bdycmWakePhase = BdycmWakePhase::WaitForSession;
        Serial.println("[BDYCM WAKE] fourth 7DF 22 C104 sent");
        return;
    }

    bdycmAccessReady = true;
    bdycmWakePhase = BdycmWakePhase::Complete;
    Serial.println("[BDYCM WAKE] access delay complete; default session may start");
}

bool beginPending(
    const RequestKind kind,
    const ModuleRoute& route,
    const uint16_t code,
    const int8_t sessionIndex,
    const uint8_t* data,
    const size_t length,
    const uint32_t nowMs)
{
    PendingRequest& request = pending[busIndex(route.bus)];
    if (request.active || !sendRaw(route.bus, route.requestId, data, length))
    {
        return false;
    }

    request.active = true;
    request.kind = kind;
    request.route = route;
    request.code = code;
    request.sessionIndex = sessionIndex;
    request.sentMs = nowMs;
    request.startedMs = nowMs;
    request.responsePending = false;
    isoTp[busIndex(route.bus)].reset();
    return true;
}

bool sendSessionRequest(const size_t index, const uint32_t nowMs)
{
    SessionState& session = sessions[index];
    const uint8_t frame[8] = {0x02, 0x10, session.subfunction, 0, 0, 0, 0, 0};
    session.lastAttemptMs = nowMs;
    return beginPending(RequestKind::Session, session.route, session.subfunction, static_cast<int8_t>(index), frame, sizeof(frame), nowMs);
}

bool sendTesterPresent(const size_t index, const uint32_t nowMs)
{
    const uint8_t frame[8] = {0x02, 0x3E, 0x00, 0, 0, 0, 0, 0};
    SessionState& session = sessions[index];
    session.lastTesterPresentMs = nowMs;
    return beginPending(RequestKind::TesterPresent, session.route, 0x00, static_cast<int8_t>(index), frame, sizeof(frame), nowMs);
}

bool sendPollItem(PollItem& item, const uint32_t nowMs)
{
    uint8_t frame[8] = {};
    if (item.kind == RequestKind::Mode01)
    {
        frame[0] = 0x02;
        frame[1] = 0x01;
        frame[2] = static_cast<uint8_t>(item.code);
    }
    else
    {
        frame[0] = 0x03;
        frame[1] = 0x22;
        frame[2] = static_cast<uint8_t>(item.code >> 8);
        frame[3] = static_cast<uint8_t>(item.code & 0xFF);
    }

    item.lastRequestMs = nowMs;
    return beginPending(item.kind, item.route, item.code, item.requiredSession, frame, sizeof(frame), nowMs);
}

bool sendReadDtc(const ConfirmedModuleAccess& module, const uint32_t nowMs)
{
    const uint8_t frame[8] = {
        0x03,
        DtcProtocol::kReadService,
        DtcProtocol::kReportByStatusMask,
        DtcProtocol::kConfirmedStatusMask,
        0,
        0,
        0,
        0,
    };
    return beginPending(
        RequestKind::ReadDtc,
        module.route,
        DtcProtocol::kReportByStatusMask,
        dtcSessionIndex(module),
        frame,
        sizeof(frame),
        nowMs);
}

bool sendFlowControl(const PendingRequest& request)
{
    const uint8_t flowControl[8] = {0x30, 0x00, 0x00, 0, 0, 0, 0, 0};
    return sendRaw(request.route.bus, request.route.requestId, flowControl, sizeof(flowControl));
}

void clearPending(const CanBus bus)
{
    pending[busIndex(bus)] = {};
    isoTp[busIndex(bus)].reset();
}

bool can2DiscoveryInProgress()
{
    return can2DiscoveryPhase != Can2DiscoveryPhase::Inactive &&
           can2DiscoveryPhase != Can2DiscoveryPhase::Complete &&
           can2DiscoveryPhase != Can2DiscoveryPhase::RetryDelay;
}

uint8_t requestService(const RequestKind kind)
{
    switch (kind)
    {
    case RequestKind::Session:
        return 0x10;
    case RequestKind::TesterPresent:
        return 0x3E;
    case RequestKind::Mode01:
        return 0x01;
    case RequestKind::ReadDid:
        return 0x22;
    case RequestKind::ReadDtc:
        return DtcProtocol::kReadService;
    case RequestKind::None:
        return 0x00;
    }
    return 0x00;
}

void noteCan2MatchedResponse(const ModuleRoute& route, const uint32_t nowMs)
{
    if (route.bus != CanBus::Can2)
    {
        return;
    }
    if (route.responseId == FordRoutes::Gwm.responseId)
    {
        can2GwmLastMatchedResponseMs = nowMs;
    }
    else if (route.responseId == FordRoutes::Ipc.responseId)
    {
        can2IpcLastMatchedResponseMs = nowMs;
    }
}

void resetCan2Target(const size_t sessionIndex, bool& present, uint32_t& lastMatchedResponseMs)
{
    SessionState& session = sessions[sessionIndex];
    session.active = false;
    session.lastAttemptMs = 0;
    session.lastTesterPresentMs = 0;
    present = false;
    lastMatchedResponseMs = 0;
}

bool can2RouteDiscovered(const ModuleRoute& route)
{
    if (route.bus != CanBus::Can2 || can2DiscoveryPhase != Can2DiscoveryPhase::Complete)
    {
        return route.bus != CanBus::Can2;
    }
    if (route.requestId == FordRoutes::Gwm.requestId)
    {
        return can2GwmPresent;
    }
    if (route.requestId == FordRoutes::Ipc.requestId)
    {
        return can2IpcPresent;
    }
    if (route.requestId == FordRoutes::Pscm.requestId)
    {
        return true;
    }
    return false;
}

void beginCan2Discovery(const uint32_t nowMs, const bool preservePresent = false)
{
    if (!buses[1].started)
    {
        can2DiscoveryPhase = Can2DiscoveryPhase::Inactive;
        return;
    }

    clearPending(CanBus::Can2);
    if (!preservePresent)
    {
        resetCan2Target(kGwmSessionIndex, can2GwmPresent, can2GwmLastMatchedResponseMs);
        resetCan2Target(kIpcSessionIndex, can2IpcPresent, can2IpcLastMatchedResponseMs);
    }
    else
    {
        if (!can2GwmPresent)
        {
            resetCan2Target(kGwmSessionIndex, can2GwmPresent, can2GwmLastMatchedResponseMs);
        }
        if (!can2IpcPresent)
        {
            resetCan2Target(kIpcSessionIndex, can2IpcPresent, can2IpcLastMatchedResponseMs);
        }
    }

    can2C104BurstCount = 0;
    can2DiscoveryNotBeforeMs = nowMs;
    const bool retryMissingTarget = preservePresent && (can2GwmPresent || can2IpcPresent);
    can2DiscoveryPhase = retryMissingTarget
                             ? Can2DiscoveryPhase::SendFunctionalDiscovery
                             : Can2DiscoveryPhase::SendC104Burst;
    Serial.printf("[CAN2 DISCOVERY] functional 7DF handshake GWM=%s IPC=%s\n",
                  can2GwmPresent ? "confirmed" : "probe",
                  can2IpcPresent ? "confirmed" : "probe");
}

bool sendCan2FunctionalDid(const uint16_t did)
{
    const uint8_t frame[8] = {
        0x03,
        0x22,
        static_cast<uint8_t>(did >> 8),
        static_cast<uint8_t>(did & 0xFF),
        0,
        0,
        0,
        0,
    };
    return sendRaw(CanBus::Can2, 0x7DF, frame, sizeof(frame));
}

void finishCan2Discovery(const uint32_t nowMs)
{
    if (can2GwmPresent || can2IpcPresent)
    {
        can2DiscoveryPhase = Can2DiscoveryPhase::Complete;
        can2NextMissingProbeMs = (!can2GwmPresent || !can2IpcPresent)
                                     ? nowMs + ProjectConfig::kCan2DiscoveryRetryMs
                                     : 0;
        Serial.printf("[CAN2 DISCOVERY] complete GWM=%s IPC=%s\n",
                      can2GwmPresent ? "YES" : "NO",
                      can2IpcPresent ? "YES" : "NO");
        return;
    }

    can2DiscoveryPhase = Can2DiscoveryPhase::RetryDelay;
    can2DiscoveryNotBeforeMs = nowMs + ProjectConfig::kCan2DiscoveryRetryMs;
    can2NextMissingProbeMs = 0;
    Serial.printf("[CAN2 DISCOVERY] no responders; retry in %lu ms\n",
                  static_cast<unsigned long>(ProjectConfig::kCan2DiscoveryRetryMs));
}

void tickCan2Discovery(const uint32_t nowMs)
{
    if (vehicleMode != VehicleProfile::Ranger) return;
    if (!buses[1].started)
    {
        return;
    }

    // A scan uses only the already-confirmed access sequence. Once that
    // sequence has completed, keep discovery retries from interrupting it.
    if (dtcScanActive() &&
        (can2DiscoveryPhase == Can2DiscoveryPhase::Complete ||
         can2DiscoveryPhase == Can2DiscoveryPhase::RetryDelay))
    {
        return;
    }

    if (can2DiscoveryPhase == Can2DiscoveryPhase::Inactive)
    {
        beginCan2Discovery(nowMs);
        return;
    }

    if (can2DiscoveryPhase == Can2DiscoveryPhase::Complete)
    {
        if (pending[1].active)
        {
            return;
        }

        if (can2GwmPresent && can2GwmLastMatchedResponseMs != 0 &&
            static_cast<uint32_t>(nowMs - can2GwmLastMatchedResponseMs) >= ProjectConfig::kCan2DiscoverySilenceMs)
        {
            Serial.println("[CAN2 DISCOVERY] GWM diagnostic responses stale; marking GWM absent");
            resetCan2Target(kGwmSessionIndex, can2GwmPresent, can2GwmLastMatchedResponseMs);
        }
        if (can2IpcPresent && can2IpcLastMatchedResponseMs != 0 &&
            static_cast<uint32_t>(nowMs - can2IpcLastMatchedResponseMs) >= ProjectConfig::kCan2DiscoverySilenceMs)
        {
            Serial.println("[CAN2 DISCOVERY] IPC diagnostic responses stale; marking IPC absent");
            resetCan2Target(kIpcSessionIndex, can2IpcPresent, can2IpcLastMatchedResponseMs);
        }

        if (!can2GwmPresent && !can2IpcPresent)
        {
            beginCan2Discovery(nowMs, false);
        }
        else if ((!can2GwmPresent || !can2IpcPresent) &&
                 (can2NextMissingProbeMs == 0 || static_cast<int32_t>(nowMs - can2NextMissingProbeMs) >= 0))
        {
            beginCan2Discovery(nowMs, true);
        }
        return;
    }

    if (can2DiscoveryPhase == Can2DiscoveryPhase::RetryDelay)
    {
        if (static_cast<int32_t>(nowMs - can2DiscoveryNotBeforeMs) >= 0)
        {
            beginCan2Discovery(nowMs);
        }
        return;
    }

    switch (can2DiscoveryPhase)
    {
    case Can2DiscoveryPhase::SendC104Burst:
        if (static_cast<uint32_t>(nowMs - buses[1].lastTxMs) < ProjectConfig::kMinimumTxGapMs)
        {
            return;
        }
        if (!sendCan2FunctionalDid(0xC104))
        {
            finishCan2Discovery(nowMs);
            return;
        }
        ++can2C104BurstCount;
        Serial.printf("[CAN2 DISCOVERY] functional C104 %u/3 sent\n",
                      static_cast<unsigned int>(can2C104BurstCount));
        can2DiscoveryNotBeforeMs = nowMs + ProjectConfig::kCan2C104ReplyWindowMs;
        can2DiscoveryPhase = Can2DiscoveryPhase::ListenC104Burst;
        break;
    case Can2DiscoveryPhase::ListenC104Burst:
        if (static_cast<int32_t>(nowMs - can2DiscoveryNotBeforeMs) < 0)
        {
            return;
        }
        if (can2C104BurstCount < 3)
        {
            can2DiscoveryPhase = Can2DiscoveryPhase::SendC104Burst;
        }
        else
        {
            can2DiscoveryNotBeforeMs = nowMs + ProjectConfig::kCan2C104FirstDelayMs;
            can2DiscoveryPhase = Can2DiscoveryPhase::WaitAfterC104Burst;
        }
        break;
    case Can2DiscoveryPhase::WaitAfterC104Burst:
        if (static_cast<int32_t>(nowMs - can2DiscoveryNotBeforeMs) >= 0)
        {
            can2DiscoveryPhase = Can2DiscoveryPhase::SendC104Fourth;
        }
        break;
    case Can2DiscoveryPhase::SendC104Fourth:
        if (static_cast<uint32_t>(nowMs - buses[1].lastTxMs) < ProjectConfig::kMinimumTxGapMs)
        {
            return;
        }
        if (!sendCan2FunctionalDid(0xC104))
        {
            finishCan2Discovery(nowMs);
            return;
        }
        Serial.println("[CAN2 DISCOVERY] functional C104 4/4 sent");
        can2DiscoveryNotBeforeMs = nowMs + ProjectConfig::kCan2C104FourthReplyWindowMs;
        can2DiscoveryPhase = Can2DiscoveryPhase::ListenC104Fourth;
        break;
    case Can2DiscoveryPhase::ListenC104Fourth:
        if (static_cast<int32_t>(nowMs - can2DiscoveryNotBeforeMs) >= 0)
        {
            can2DiscoveryNotBeforeMs = nowMs + ProjectConfig::kCan2C104SecondDelayMs;
            can2DiscoveryPhase = Can2DiscoveryPhase::WaitBeforeDiscovery;
        }
        break;
    case Can2DiscoveryPhase::WaitBeforeDiscovery:
        if (static_cast<int32_t>(nowMs - can2DiscoveryNotBeforeMs) >= 0)
        {
            can2DiscoveryPhase = Can2DiscoveryPhase::SendFunctionalDiscovery;
        }
        break;
    case Can2DiscoveryPhase::SendFunctionalDiscovery:
        if (static_cast<uint32_t>(nowMs - buses[1].lastTxMs) < ProjectConfig::kMinimumTxGapMs)
        {
            return;
        }
        if (!sendCan2FunctionalDid(0x0202))
        {
            finishCan2Discovery(nowMs);
            return;
        }
        Serial.println("[CAN2 DISCOVERY] functional 0202 sent; accepting any standard responder");
        can2DiscoveryNotBeforeMs = nowMs + ProjectConfig::kCan2DiscoveryReplyWindowMs;
        can2DiscoveryPhase = Can2DiscoveryPhase::ListenFunctionalDiscovery;
        break;
    case Can2DiscoveryPhase::ListenFunctionalDiscovery:
        if (static_cast<int32_t>(nowMs - can2DiscoveryNotBeforeMs) >= 0)
        {
            finishCan2Discovery(nowMs);
        }
        break;
    case Can2DiscoveryPhase::Inactive:
    case Can2DiscoveryPhase::Complete:
    case Can2DiscoveryPhase::RetryDelay:
        break;
    }
}

bool dtcModuleAccessReady(const ConfirmedModuleAccess& module)
{
    if (module.route.bus == CanBus::Can2)
    {
        const bool discoveryPrepared = can2DiscoveryPhase == Can2DiscoveryPhase::Complete ||
                                       can2DiscoveryPhase == Can2DiscoveryPhase::RetryDelay;
        if (!discoveryPrepared)
        {
            return false;
        }
        if (module.route.requestId == FordRoutes::Gwm.requestId && !can2GwmPresent)
        {
            return false;
        }
        if (module.route.requestId == FordRoutes::Ipc.requestId && !can2IpcPresent)
        {
            return false;
        }
    }

    if (module.route.requestId == FordRoutes::Bdycm.requestId && !bdycmAccessReady)
    {
        return false;
    }

    const int8_t sessionIndex = dtcSessionIndex(module);
    if (module.session == DiagnosticSessionRequirement::None)
    {
        return true;
    }
    return sessionIndex >= 0 && sessions[sessionIndex].active;
}

void tickDtcScan(const uint32_t nowMs)
{
    if (!dtcScanActive())
    {
        return;
    }

    const ConfirmedModuleAccess& module = FordPx2Profile::Modules[dtcScan.currentIndex];
    const size_t index = busIndex(module.route.bus);
    if (!buses[index].started)
    {
        finishCurrentDtcModule(DtcModuleState::NoResponse, DtcModuleError::AccessTimeout, 0, nowMs);
        return;
    }

    const bool can2DiscoveryPrepared = module.route.bus != CanBus::Can2 ||
                                       can2DiscoveryPhase == Can2DiscoveryPhase::Complete ||
                                       can2DiscoveryPhase == Can2DiscoveryPhase::RetryDelay;
    if (can2DiscoveryPrepared)
    {
        const bool missingConfirmedTarget =
            (module.route.requestId == FordRoutes::Gwm.requestId && !can2GwmPresent) ||
            (module.route.requestId == FordRoutes::Ipc.requestId && !can2IpcPresent);
        if (missingConfirmedTarget)
        {
            finishCurrentDtcModule(DtcModuleState::NoResponse, DtcModuleError::AccessTimeout, 0, nowMs);
            return;
        }
    }

    if (!pending[index].active && !dtcModuleAccessReady(module) &&
        static_cast<uint32_t>(nowMs - dtcScan.currentStartedMs) >= ProjectConfig::kDtcModuleAccessTimeoutMs)
    {
        finishCurrentDtcModule(DtcModuleState::NoResponse, DtcModuleError::AccessTimeout, 0, nowMs);
    }
}

void handleCompletedPayload(const CanBus bus, const uint8_t* payload, const size_t length, const uint32_t nowMs)
{
    PendingRequest& request = pending[busIndex(bus)];
    if (!request.active || !payload || length == 0)
    {
        return;
    }

    const uint8_t service = payload[0];
    if (service == 0x7F && length >= 3)
    {
        const uint8_t rejectedService = payload[1];
        const uint8_t nrc = payload[2];
        if (rejectedService != requestService(request.kind))
        {
            Serial.printf("[UDS] %s ignored unmatched NRC for service 0x%02X\n", request.route.name, rejectedService);
            return;
        }
        if (request.kind == RequestKind::ReadDtc && dtcScanActive())
        {
            auto& report = dtcResults[dtcScan.currentIndex].report;
            report.rawLength = length < DtcProtocol::kMaxRawResponse ? length : DtcProtocol::kMaxRawResponse;
            std::memcpy(report.rawResponse, payload, report.rawLength);
        }
        if (nrc == 0x78)
        {
            if (static_cast<uint32_t>(nowMs - request.startedMs) >= ProjectConfig::kResponsePendingMaxMs)
            {
                Serial.printf("[UDS] %s response-pending limit reached for service 0x%02X\n",
                              request.route.name,
                              rejectedService);
                if (request.kind == RequestKind::ReadDtc)
                {
                    finishCurrentDtcModule(
                        DtcModuleState::Error,
                        DtcModuleError::ResponsePendingTimeout,
                        0,
                        nowMs);
                }
                clearPending(bus);
                return;
            }
            request.responsePending = true;
            request.sentMs = nowMs;
            Serial.printf("[UDS] %s response pending for service 0x%02X\n", request.route.name, rejectedService);
            return;
        }
        Serial.printf("[UDS] %s rejected service 0x%02X NRC 0x%02X\n", request.route.name, rejectedService, nrc);
        if (request.sessionIndex >= 0 && (nrc == 0x7E || nrc == 0x7F))
        {
            sessions[request.sessionIndex].active = false;
        }
        if (request.kind == RequestKind::ReadDtc)
        {
            finishCurrentDtcModule(DtcModuleState::Error, DtcModuleError::NegativeResponse, nrc, nowMs);
        }
        clearPending(bus);
        return;
    }

    bool matched = false;
    if (request.kind == RequestKind::Session && service == 0x50 && length >= 2 && payload[1] == request.code)
    {
        matched = true;
        SessionState& session = sessions[request.sessionIndex];
        session.active = true;
        session.lastTesterPresentMs = nowMs;
        Serial.printf("[UDS] %s session 0x%02X active on CAN%u\n",
                      session.route.name,
                      session.subfunction,
                      bus == CanBus::Can1 ? 1U : 2U);
    }
    else if (request.kind == RequestKind::TesterPresent && service == 0x7E && length >= 2 && payload[1] == request.code)
    {
        matched = true;
    }
    else if (request.kind == RequestKind::Mode01 && service == 0x41 && length >= 2 && payload[1] == request.code)
    {
        matched = true;
        decodeMode01(payload[1], &payload[2], length - 2, nowMs, liveData);
    }
    else if (request.kind == RequestKind::ReadDid && service == 0x62 && length >= 3)
    {
        const uint16_t did = static_cast<uint16_t>((static_cast<uint16_t>(payload[1]) << 8) | payload[2]);
        if (did == request.code)
        {
            matched = true;
            if (bus == CanBus::Can2 && did == 0x0202)
            {
                if (request.route.responseId == FordRoutes::Gwm.responseId)
                {
                    const bool firstConfirmation = !can2GwmPresent;
                    can2GwmPresent = true;
                    if (firstConfirmation)
                    {
                        Serial.println("[CAN2 DISCOVERY] GWM confirmed by DID 0202");
                    }
                }
                else if (request.route.responseId == FordRoutes::Ipc.responseId)
                {
                    const bool firstConfirmation = !can2IpcPresent;
                    can2IpcPresent = true;
                    if (firstConfirmation)
                    {
                        Serial.println("[CAN2 DISCOVERY] IPC confirmed by DID 0202");
                    }
                }
            }
            decodeFordDid(request.route.responseId, did, &payload[3], length - 3, nowMs, liveData);
        }
    }
    else if (request.kind == RequestKind::ReadDtc && service == 0x59 &&
             (length < 2 || payload[1] == DtcProtocol::kReportByStatusMask))
    {
        matched = true;
        DtcModuleResult& result = dtcResults[dtcScan.currentIndex];
        const DtcParseResult parseResult = parseDtcReport(payload, length, result.report);
        if (parseResult == DtcParseResult::Complete)
        {
            const DtcModuleState state = result.report.reportedCount == 0
                                             ? DtcModuleState::NoDtcs
                                             : DtcModuleState::DtcsPresent;
            finishCurrentDtcModule(state, DtcModuleError::None, 0, nowMs);
        }
        else
        {
            finishCurrentDtcModule(DtcModuleState::Error, DtcModuleError::MalformedResponse, 0, nowMs);
        }
    }

    if (!matched)
    {
        Serial.printf("[UDS] %s ignored response 0x%02X that did not match the pending request\n",
                      request.route.name,
                      service);
        return;
    }

    noteCan2MatchedResponse(request.route, nowMs);
    clearPending(bus);
}

bool handleCan2FunctionalDiscoveryFrame(
    const uint32_t canId,
    const uint8_t* data,
    const size_t length,
    const uint32_t nowMs)
{
    uint16_t did = 0;
    if (can2DiscoveryPhase == Can2DiscoveryPhase::ListenC104Burst ||
        can2DiscoveryPhase == Can2DiscoveryPhase::ListenC104Fourth)
    {
        did = 0xC104;
    }
    else if (can2DiscoveryPhase == Can2DiscoveryPhase::ListenFunctionalDiscovery)
    {
        did = 0x0202;
    }
    else
    {
        return false;
    }

    const FunctionalDidResponse response = classifyFunctionalDidResponse(data, length, did);
    if (response == FunctionalDidResponse::None)
    {
        return false;
    }
    if (response == FunctionalDidResponse::Negative)
    {
        Serial.printf("[CAN2 DISCOVERY] functional DID %04X negative response=%03lX\n",
                      static_cast<unsigned int>(did),
                      static_cast<unsigned long>(canId));
        return true;
    }

    Serial.printf("[CAN2 DISCOVERY] functional DID %04X positive response=%03lX%s\n",
                  static_cast<unsigned int>(did),
                  static_cast<unsigned long>(canId),
                  response == FunctionalDidResponse::PositiveFirstFrame ? " multi-frame" : "");

    if (response == FunctionalDidResponse::PositiveFirstFrame && canId >= 8)
    {
        const uint8_t flowControl[8] = {0x30, 0x00, 0x00, 0, 0, 0, 0, 0};
        sendRaw(CanBus::Can2, canId - 8, flowControl, sizeof(flowControl));
    }

    if (did != 0x0202)
    {
        return true;
    }

    if (canId == FordRoutes::Gwm.responseId)
    {
        if (!can2GwmPresent)
        {
            Serial.println("[CAN2 DISCOVERY] GWM confirmed by functional DID 0202");
        }
        can2GwmPresent = true;
        can2GwmLastMatchedResponseMs = nowMs;
    }
    else if (canId == FordRoutes::Ipc.responseId)
    {
        if (!can2IpcPresent)
        {
            Serial.println("[CAN2 DISCOVERY] IPC confirmed by functional DID 0202");
        }
        can2IpcPresent = true;
        can2IpcLastMatchedResponseMs = nowMs;
    }
    return true;
}

void handleCanFrame(const CanBus bus, const uint32_t canId, const uint8_t* data, const size_t length, const uint32_t nowMs)
{
    bool diagnosticId = canId >= 0x7E8 && canId <= 0x7EF;
    for (const auto& module : FordPx2Profile::Modules)
        diagnosticId |= module.route.bus == bus && module.route.responseId == canId;
    if (diagnosticId) diagnosticTrace.add(nowMs, bus == CanBus::Can1 ? 1 : 2,
        DiagnosticTrace::Direction::Rx, canId, data, length);
    if (bus == CanBus::Can1) {
        obdReader.onFrame(canId, data, length, nowMs, sendObdFrame, nullptr);
        vinReader.onFrame(canId, data, length, nowMs, sendObdFrame, nullptr);
    }
    BusState& busState = buses[busIndex(bus)];
    busState.lastRxMs = nowMs;
    if (vehicleMode == VehicleProfile::GenericObd) return;

    if (bus == CanBus::Can2 && handleCan2FunctionalDiscoveryFrame(canId, data, length, nowMs))
    {
        return;
    }

    PendingRequest& request = pending[busIndex(bus)];
    if (!request.active || canId != request.route.responseId)
    {
        return;
    }

    IsoTpReassembler& assembler = isoTp[busIndex(bus)];
    if (request.kind == RequestKind::ReadDtc && data && length)
    {
        const uint8_t type = data[0] >> 4;
        const size_t offset = type == 0 ? 1 : type == 1 ? 2 : 0;
        if (offset && length > offset) {
            const bool positive = data[offset] == 0x59 &&
                (length <= offset + 1 || data[offset + 1] == DtcProtocol::kReportByStatusMask);
            const bool negative = data[offset] == 0x7F && length > offset + 1 && data[offset + 1] == 0x19;
            if (!positive && !negative) return;
        }
    }
    if (request.kind == RequestKind::ReadDtc && assembler.expire(nowMs, ProjectConfig::kIsoTpTimeoutMs))
    {
        finishCurrentDtcModule(DtcModuleState::Error, DtcModuleError::TransportTimeout, 0, nowMs);
        clearPending(bus);
        return;
    }
    const IsoTpReassembler::Result result = assembler.ingest(canId, data, length, nowMs);
    if (result == IsoTpReassembler::Result::Started)
    {
        request.sentMs = nowMs;
        if (!sendFlowControl(request))
        {
            if (request.kind == RequestKind::ReadDtc)
                finishCurrentDtcModule(DtcModuleState::Error, DtcModuleError::TransmitFailed, 0, nowMs);
            clearPending(bus);
        }
    }
    else if (result == IsoTpReassembler::Result::Continued)
    {
        request.sentMs = nowMs;
    }
    else if (result == IsoTpReassembler::Result::Complete)
    {
        handleCompletedPayload(bus, assembler.payload(), assembler.payloadLength(), nowMs);
    }
    else if (result == IsoTpReassembler::Result::Error || result == IsoTpReassembler::Result::Overflow)
    {
        Serial.printf("[ISOTP] Reassembly error from %s\n", request.route.name);
        if (request.kind == RequestKind::ReadDtc)
        {
            const bool overflow = result == IsoTpReassembler::Result::Overflow;
            dtcResults[dtcScan.currentIndex].report.truncated = overflow;
            if (overflow) {
                const uint8_t fc[8] = {0x32, 0, 0, 0, 0, 0, 0, 0};
                sendRaw(bus, request.route.requestId, fc, sizeof(fc));
            }
            finishCurrentDtcModule(DtcModuleState::Error,
                overflow ? DtcModuleError::Overflow : DtcModuleError::MalformedResponse, 0, nowMs);
        }
        clearPending(bus);
    }
}

void pollCanFrames()
{
    const uint32_t nowMs = millis();
    if (buses[0].started)
    {
        twai_message_t frame{};
        while (twai_receive(&frame, 0) == ESP_OK)
        {
            if (!frame.extd && !frame.rtr)
            {
                handleCanFrame(CanBus::Can1, frame.identifier, frame.data, frame.data_length_code, nowMs);
            }
        }
    }

    if (buses[1].started)
    {
        can_frame frame{};
        while (can2Controller.readMessage(&frame) == MCP2515::ERROR_OK)
        {
            ++can2ReceivedFrameCount;
            if ((frame.can_id & (CAN_EFF_FLAG | CAN_RTR_FLAG | CAN_ERR_FLAG)) == 0)
            {
                const uint32_t canId = frame.can_id & CAN_SFF_MASK;
                handleCanFrame(CanBus::Can2, canId, frame.data, frame.can_dlc, nowMs);
            }
        }
        if (static_cast<uint32_t>(nowMs - lastCan2CountLogMs) >= 1000U)
        {
            lastCan2CountLogMs = nowMs;
            Serial.printf("[CAN2 RX] count=%lu\n", static_cast<unsigned long>(can2ReceivedFrameCount));
        }
    }
}

void expireRequests(const uint32_t nowMs)
{
    for (size_t index = 0; index < 2; ++index)
    {
        const bool transportExpired = isoTp[index].expire(nowMs, ProjectConfig::kIsoTpTimeoutMs);
        PendingRequest& request = pending[index];
        if (request.active && request.kind == RequestKind::ReadDtc && transportExpired)
        {
            ++buses[index].timeouts;
            finishCurrentDtcModule(DtcModuleState::Error, DtcModuleError::TransportTimeout, 0, nowMs);
            clearPending(index == 0 ? CanBus::Can1 : CanBus::Can2);
            continue;
        }
        const uint32_t requestTimeoutMs = request.responsePending
                                              ? ProjectConfig::kResponsePendingTimeoutMs
                                              : ProjectConfig::kRequestTimeoutMs;
        const bool withinResponseWindow = static_cast<uint32_t>(nowMs - request.sentMs) <= requestTimeoutMs;
        const bool withinAbsoluteLimit = !request.responsePending ||
                                         static_cast<uint32_t>(nowMs - request.startedMs) <= ProjectConfig::kResponsePendingMaxMs;
        if (!request.active || (withinResponseWindow && withinAbsoluteLimit))
        {
            continue;
        }

        ++buses[index].timeouts;
        Serial.printf("[CAN%u TIMEOUT] count=%lu request=%s ID=%03lX\n",
                      static_cast<unsigned int>(index + 1),
                      static_cast<unsigned long>(buses[index].timeouts),
                      request.route.name,
                      static_cast<unsigned long>(request.route.requestId));
        if ((request.kind == RequestKind::Session || request.kind == RequestKind::TesterPresent) && request.sessionIndex >= 0)
        {
            sessions[request.sessionIndex].active = false;
        }
        if (request.kind == RequestKind::ReadDtc)
        {
            finishCurrentDtcModule(
                DtcModuleState::NoResponse,
                request.responsePending ? DtcModuleError::ResponsePendingTimeout : DtcModuleError::None,
                0,
                nowMs);
        }
        clearPending(index == 0 ? CanBus::Can1 : CanBus::Can2);
    }
}

bool scheduleSessionWork(const CanBus bus, const uint32_t nowMs)
{
    for (size_t index = 0; index < sizeof(sessions) / sizeof(sessions[0]); ++index)
    {
        SessionState& session = sessions[index];
        if (session.route.bus != bus)
        {
            continue;
        }
        if (bus == CanBus::Can2 && !can2RouteDiscovered(session.route))
        {
            continue;
        }
        if (session.route.requestId == FordRoutes::Bdycm.requestId && !bdycmAccessReady)
        {
            continue;
        }

        if (!session.active)
        {
            if (session.lastAttemptMs == 0 || static_cast<uint32_t>(nowMs - session.lastAttemptMs) >= ProjectConfig::kSessionRetryMs)
            {
                return sendSessionRequest(index, nowMs);
            }
            continue;
        }

        if (static_cast<uint32_t>(nowMs - session.lastTesterPresentMs) >= ProjectConfig::kTesterPresentMs)
        {
            return sendTesterPresent(index, nowMs);
        }
    }
    return false;
}

void scheduleBus(const CanBus bus, const uint32_t nowMs)
{
    const size_t index = busIndex(bus);
    if (!buses[index].started || pending[index].active ||
        static_cast<uint32_t>(nowMs - buses[index].lastTxMs) < ProjectConfig::kMinimumTxGapMs)
    {
        return;
    }

    if (vehicleMode == VehicleProfile::GenericObd) {
        if (bus == CanBus::Can1) {
            obdReader.tick(nowMs,sendObdFrame,nullptr,true);
            vinReader.tick(nowMs,sendObdFrame,nullptr,true);
        }
        return;
    }

    if (bus == CanBus::Can1 && (obdReader.active() || vinReader.active()))
    {
        // Preserve session maintenance while reserving PCM/TCM response IDs for OBD.
        if (!bdycmAccessReady || scheduleSessionWork(bus, nowMs)) return;
        obdReader.tick(nowMs, sendObdFrame, nullptr, true);
        vinReader.tick(nowMs, sendObdFrame, nullptr, true);
        return;
    }
    if (diagnosticCooldown) { scheduleSessionWork(bus, nowMs); return; }

    if (dtcScanActive())
    {
        const ConfirmedModuleAccess& module = FordPx2Profile::Modules[dtcScan.currentIndex];
        if (module.route.bus == bus)
        {
            if (!dtcModuleAccessReady(module))
            {
                scheduleSessionWork(bus, nowMs);
                return;
            }
            if (!sendReadDtc(module, nowMs))
            {
                finishCurrentDtcModule(DtcModuleState::Error, DtcModuleError::TransmitFailed, 0, nowMs);
            }
            else
            {
                Serial.printf("[DTC READ] %s %03lX->%03lX request 19 02 8F\n",
                              module.route.name,
                              static_cast<unsigned long>(module.route.requestId),
                              static_cast<unsigned long>(module.route.responseId));
            }
            return;
        }
    }

    if (scheduleSessionWork(bus, nowMs))
    {
        return;
    }

    constexpr size_t pollItemCount = sizeof(pollItems) / sizeof(pollItems[0]);
    const size_t itemIndex = pollSchedulers[index].select(pollItemCount, [&](size_t candidate) {
        const PollItem& item = pollItems[candidate];
        if (item.route.bus != bus)
        {
            return false;
        }
        if (bus == CanBus::Can2 && !can2RouteDiscovered(item.route))
        {
            return false;
        }
        if (item.requiredSession >= 0 && !sessions[item.requiredSession].active)
        {
            return false;
        }
        return PollScheduler::due(item.lastRequestMs, item.periodMs, nowMs);
    }, [&](size_t candidate) { return pollItems[candidate].priority; });
    if (itemIndex < pollItemCount)
    {
        PollItem& item = pollItems[itemIndex];
        if (sendPollItem(item, nowMs))
        {
            pollSchedulers[index].dispatched(itemIndex, pollItemCount, item.priority);
        }
    }
}

bool startCan1()
{
    const twai_general_config_t general = TWAI_GENERAL_CONFIG_DEFAULT(
        static_cast<gpio_num_t>(ProjectConfig::kCan1TxPin),
        static_cast<gpio_num_t>(ProjectConfig::kCan1RxPin),
        TWAI_MODE_NORMAL);
    const twai_timing_config_t timing = TWAI_TIMING_CONFIG_500KBITS();
    const twai_filter_config_t filter = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    if (twai_driver_install(&general, &timing, &filter) != ESP_OK)
    {
        return false;
    }
    if (twai_start() != ESP_OK)
    {
        twai_driver_uninstall();
        return false;
    }
    buses[0].started = true;
    return true;
}

bool startCan2()
{
    pinMode(ProjectConfig::kCan2CsPin, OUTPUT);
    digitalWrite(ProjectConfig::kCan2CsPin, HIGH);
    pinMode(ProjectConfig::kCan2IrqPin, INPUT_PULLUP);
    SPI.begin(ProjectConfig::kCan2SckPin, ProjectConfig::kCan2MisoPin, ProjectConfig::kCan2MosiPin, ProjectConfig::kCan2CsPin);
    can2SpiReady = true;

    const MCP2515::ERROR resetResult = can2Controller.reset();
    Serial.printf("[CAN2 INIT] reset result=%d\n", static_cast<int>(resetResult));
    if (resetResult != MCP2515::ERROR_OK)
        return false;
    const MCP2515::ERROR bitrateResult = can2Controller.setBitrate(CAN_500KBPS, MCP_16MHZ);
    Serial.printf("[CAN2 INIT] setBitrate result=%d\n", static_cast<int>(bitrateResult));
    if (bitrateResult != MCP2515::ERROR_OK)
        return false;
    const MCP2515::ERROR modeResult = can2Controller.setNormalMode();
    Serial.printf("[CAN2 INIT] normal mode result=%d\n", static_cast<int>(modeResult));
    if (modeResult != MCP2515::ERROR_OK)
        return false;

    buses[1].started = true;
    return true;
}

void parkCan2()
{
    if (!can2SpiReady) {
        pinMode(ProjectConfig::kCan2CsPin, OUTPUT); digitalWrite(ProjectConfig::kCan2CsPin, HIGH);
        pinMode(ProjectConfig::kCan2IrqPin, INPUT_PULLUP);
        SPI.begin(ProjectConfig::kCan2SckPin, ProjectConfig::kCan2MisoPin, ProjectConfig::kCan2MosiPin, ProjectConfig::kCan2CsPin);
        can2SpiReady = true;
    }
    // Reset clears queued MCP2515 transmissions and leaves it in configuration mode.
    const auto result=can2Controller.reset(); buses[1].started=false;
    Serial.printf("[CAN2] Parked for Generic OBD; reset result=%d\n",static_cast<int>(result));
}

void loadVehicleMode()
{
    Preferences storage;
    if (storage.begin("greatscan-mode",true)) {
        const uint8_t stored=storage.getUChar("mode",VehicleProfile::Ranger); storage.end();
        vehicleMode=VehicleProfile::valid(stored)?static_cast<VehicleProfile::Mode>(stored):VehicleProfile::GenericObd;
    }
}

void appendMetricJson(String& json, const char* key, const Metric& metric, const uint32_t nowMs, const uint32_t staleMs, const uint8_t decimals)
{
    json += '"';
    json += key;
    json += "\":";
    if (metricFresh(metric, nowMs, staleMs))
        json += String(metric.value, static_cast<unsigned int>(decimals));
    else
        json += "null";
}

void appendNumberJson(
    String& json,
    const char* key,
    const double value,
    const bool valid,
    const uint8_t decimals)
{
    json += '"';
    json += key;
    json += "\":";
    if (valid)
        json += String(value, static_cast<unsigned int>(decimals));
    else
        json += "null";
}

const Metric* preferredFreshMetric(
    const Metric& preferred,
    const uint32_t preferredStaleMs,
    const Metric& fallback,
    const uint32_t fallbackStaleMs,
    const uint32_t nowMs)
{
    if (metricFresh(preferred, nowMs, preferredStaleMs))
    {
        return &preferred;
    }
    return metricFresh(fallback, nowMs, fallbackStaleMs) ? &fallback : nullptr;
}

TripSample currentTripSample(const uint32_t nowMs)
{
    TripSample sample;
    const Metric* rpm = preferredFreshMetric(
        liveData.rpm,
        ProjectConfig::kEngineRunningStaleMs,
        liveData.pcmRpm,
        ProjectConfig::kSlowMetricStaleMs,
        nowMs);
    const Metric* speed = preferredFreshMetric(
        liveData.pcmHighResolutionSpeedKph,
        ProjectConfig::kLiveMetricStaleMs,
        liveData.speedKph,
        ProjectConfig::kLiveMetricStaleMs,
        nowMs);
    const Metric* fuelRate = preferredFreshMetric(
        liveData.fuelRateLph,
        ProjectConfig::kSlowMetricStaleMs,
        liveData.pcmFuelRateLph,
        ProjectConfig::kSlowMetricStaleMs,
        nowMs);

    sample.engineRunning = rpm && rpm->value >= 300.0f;
    sample.speedValid = speed != nullptr;
    sample.speedKph = speed ? speed->value : 0.0f;
    sample.fuelRateValid = fuelRate != nullptr;
    sample.fuelRateLph = fuelRate ? fuelRate->value : 0.0f;
    sample.boostValid = metricFresh(liveData.boostKpa, nowMs, ProjectConfig::kLiveMetricStaleMs);
    sample.boostKpa = liveData.boostKpa.value;
    sample.egt12Valid = metricFresh(liveData.egt12C, nowMs, ProjectConfig::kSlowMetricStaleMs);
    sample.egt12C = liveData.egt12C.value;
    sample.egt13Valid = metricFresh(liveData.egt13C, nowMs, ProjectConfig::kSlowMetricStaleMs);
    sample.egt13C = liveData.egt13C.value;
    sample.coolantValid = metricFresh(liveData.coolantC, nowMs, ProjectConfig::kSlowMetricStaleMs);
    sample.coolantC = liveData.coolantC.value;
    sample.railPressureValid = metricFresh(liveData.fuelRailPressureMpa, nowMs, ProjectConfig::kSlowMetricStaleMs);
    sample.railPressureMpa = liveData.fuelRailPressureMpa.value;
    return sample;
}

void sendDisplayTelemetry(const uint32_t nowMs)
{
    using namespace Telemetry;
    static uint32_t lastSendMs = 0;
    if (uint32_t(nowMs - lastSendMs) < IntervalMs) return;
    lastSendMs = nowMs;
    Packet p;
    if (vehicleMode == VehicleProfile::GenericObd) {
        p.flags=GenericObdMode;
        if (buses[0].lastRxMs && uint32_t(nowMs-buses[0].lastRxMs)<ProjectConfig::kSlowMetricStaleMs) p.flags|=Can1Traffic;
        EspNowTelemetry::send(p); return;
    }
    const auto sample = currentTripSample(nowMs);
    auto metric = [&](Field field, const Metric& value, uint32_t timeout, float scale=1.0f) {
        set(p, field, value.value * scale, metricFresh(value, nowMs, timeout));
    };
    const auto live = ProjectConfig::kLiveMetricStaleMs;
    const auto slow = ProjectConfig::kSlowMetricStaleMs;
    set(p, Speed, sample.speedKph, sample.speedValid);
    const auto* rpm = preferredFreshMetric(liveData.rpm, live, liveData.pcmRpm, slow, nowMs);
    set(p, Rpm, rpm ? rpm->value : 0, rpm != nullptr);
    metric(BoostPsi, liveData.boostKpa, live, 0.14503774f);
    metric(Gear, liveData.pcmEngagedGear, slow);
    metric(Selector, liveData.tcmRangeSelectorRaw, slow);
    metric(Coolant, liveData.coolantC, slow);
    metric(FuelRemaining, liveData.fuelLevelPct, slow, ProjectConfig::kTankCapacityL / 100.0f);
    metric(Atf, liveData.tcmAtfC, slow);
    metric(Odometer, liveData.odometerKm, slow);
    set(p, FuelRate, fuelCalibration.corrected(sample.fuelRateLph), sample.fuelRateValid);
    metric(Load, liveData.engineLoadPct, slow);
    metric(EgtPre, liveData.egt13C, slow);
    metric(EgtPost, liveData.egt12C, slow);
    metric(Dpf, liveData.dpfPct, slow);
    metric(StarterVoltage, liveData.batteryVoltageV, slow);
    metric(StarterSoc, liveData.batterySocPct, slow);
    metric(Map, liveData.mapKpa, slow);
    metric(Baro, liveData.baroKpa, slow);
    metric(Maf, liveData.mafGps, slow);
    metric(Throttle, liveData.throttlePct, slow);
    metric(Intake, liveData.intakeAirC, slow);
    metric(ChargeAir, liveData.airChargeTempC, slow);
    metric(EngineSeconds, liveData.engineRunTimeS, slow);
    metric(ModuleVoltage, liveData.moduleVoltageV, slow);
    metric(FuelLevel, liveData.fuelLevelPct, slow);
    metric(Rail, liveData.fuelRailPressureMpa, slow);
    metric(DesiredRail, liveData.desiredFuelPressureMpa, slow);
    metric(FuelTemp, liveData.fuelTempC, slow);
    metric(Egr, liveData.commandedEgrPct, slow);
    metric(EgrError, liveData.egrErrorPct, slow);
    metric(CommandedGear, liveData.tcmCommandedGear, slow);
    metric(ShiftInput, liveData.tcmShiftInputRaw, slow);
    metric(OutputShaft, liveData.tcmOutputShaftRpm, slow);
    metric(AtfSensorVoltage, liveData.tcmTemperatureSensorVoltageV, slow);
    metric(TcmVoltage, liveData.tcmSupplyVoltageV, slow);
    metric(TcmHighSpeed, liveData.tcmHighResolutionSpeedKph, slow);
    metric(StarterCurrent, liveData.batteryCurrentA, slow);
    metric(StarterTemp, liveData.batteryTempC, slow);
    metric(OutsideAir, liveData.outsideAirC, slow);
    metric(Ambient, liveData.ambientC, slow);
    metric(DistanceMil, liveData.distanceMilOnKm, slow);
    metric(DistanceClear, liveData.distanceSinceCodesClearedKm, slow);
    metric(Steering, liveData.steeringWheelAngleDeg, live);
    metric(Dimmer, liveData.cornerLampDashDimActive, slow);
    metric(PcmCoolant, liveData.pcmCoolantC, slow);
    metric(PcmRpm, liveData.pcmRpm, slow);
    metric(PcmSpeed, liveData.pcmSpeedKph, slow);
    metric(PcmIntake, liveData.pcmIntakeAirC, slow);
    metric(PcmAmbient, liveData.pcmAmbientC, slow);
    metric(PcmFuelRate, liveData.pcmFuelRateLph, slow,fuelCalibration.state().factor);
    metric(TcmRpm, liveData.tcmRpm, slow);
    metric(TcmSpeed, liveData.tcmSpeedKph, slow);
    metric(StandardSpeed, liveData.speedKph, live);
    metric(PcmHighSpeed, liveData.pcmHighResolutionSpeedKph, live);
    auto trip = [&](Field first, const TripAccumulator& value) {
        const double economy = fuelCalibration.corrected(TripComputer::averageEconomyLPer100Km(value));
        const double speed = TripComputer::averageSpeedKph(value);
        set(p, first, value.distanceKm);
        set(p, Field(first+1), value.elapsedMs / 1000.0);
        set(p, Field(first+2), economy, economy > 0);
        set(p, Field(first+3), fuelCalibration.corrected(value.fuelUsedL));
        set(p, Field(first+4), economy > 0 ? p.values[FuelRemaining] * 100 / economy : 0,
            value.distanceKm >= ProjectConfig::kRangeMinimumTripDistanceKm && economy > 0 && has(p, FuelRemaining));
        set(p, Field(first+5), speed, speed >= 0);
    };
    trip(DriveDistance, tripComputer.currentDrive());
    trip(TripDistance, tripComputer.tripA());
    trip(TripBDistance, tripComputer.tripB());
    auto peaks = [&](Field first, const TripAccumulator& value) {
        set(p, first, value.maxBoostKpa * 0.14503774f, value.hasBoost);
        set(p, Field(first+1), value.maxEgt13C, value.hasEgt13);
        set(p, Field(first+2), value.maxEgt12C, value.hasEgt12);
        set(p, Field(first+3), value.maxCoolantC, value.hasCoolant);
        set(p, Field(first+4), value.maxRailPressureMpa, value.hasRailPressure);
        set(p, Field(first+5), value.movingMs / 1000.0);
    };
    peaks(DrivePeakBoost, tripComputer.currentDrive());
    peaks(TripPeakBoost, tripComputer.tripA());
    peaks(TripBPeakBoost, tripComputer.tripB());
    set(p, InstantEconomy, sample.speedKph > 0 ? fuelCalibration.corrected(sample.fuelRateLph)*100/sample.speedKph : 0,
        sample.speedValid && sample.fuelRateValid && sample.speedKph >= ProjectConfig::kInstantEconomyMinimumSpeedKph);
    // Bitfield: started, discovering, retrying, GWM present, IPC present, diagnostic live.
    const bool diagnosticLive = (can2GwmPresent && can2GwmLastMatchedResponseMs && uint32_t(nowMs-can2GwmLastMatchedResponseMs)<ProjectConfig::kCan2DiscoverySilenceMs) ||
        (can2IpcPresent && can2IpcLastMatchedResponseMs && uint32_t(nowMs-can2IpcLastMatchedResponseMs)<ProjectConfig::kCan2DiscoverySilenceMs);
    set(p, Can2State, (buses[1].started ? 1:0) | (can2DiscoveryInProgress() ? 2:0) |
        (can2DiscoveryPhase==Can2DiscoveryPhase::RetryDelay ? 4:0) | (can2GwmPresent ? 8:0) |
        (can2IpcPresent ? 16:0) | (diagnosticLive ? 32:0));
    if (sample.engineRunning) p.flags |= EngineRunning;
    if (buses[0].lastRxMs && uint32_t(nowMs-buses[0].lastRxMs) <= live) p.flags |= Can1Traffic;
    if (buses[1].lastRxMs && uint32_t(nowMs-buses[1].lastRxMs) <= live) p.flags |= Can2Traffic;
    if (metricFresh(liveData.cornerLampDashDimActive, nowMs, slow) && liveData.cornerLampDashDimActive.value == 1) p.flags |= Dimmed;
    EspNowTelemetry::send(p);
}

bool saveTripA()
{
    if (!tripPreferencesReady)
    {
        return false;
    }
    StoredTripA stored;
    stored.magic = kStoredTripMagic;
    stored.trip = tripComputer.tripA();
    const bool savedA = tripPreferences.putBytes("tripA", &stored, sizeof(stored)) == sizeof(stored);
    stored.trip = tripComputer.tripB();
    const bool savedB = tripPreferences.putBytes("tripB", &stored, sizeof(stored)) == sizeof(stored);
    lastTripSaveMs = millis();
    if(fuelCalibrationDirty && saveFuelCalibration(fuelCalibration.state())) fuelCalibrationDirty=false;
    return savedA && savedB;
}

void beginTripComputer(const uint32_t nowMs)
{
    loadFuelCalibration();lastFuelTickMs=nowMs;
    tripComputer.begin(nowMs);
    tripPreferencesReady = tripPreferences.begin("greatscan-trip", false);
    if (!tripPreferencesReady)
    {
        return;
    }

    StoredTripA stored;
    if (tripPreferences.getBytesLength("tripA") == sizeof(stored) && tripPreferences.getBytes("tripA", &stored, sizeof(stored)) == sizeof(stored) &&
        stored.magic == kStoredTripMagic)
    {
        tripComputer.restoreTripA(stored.trip);
        Serial.printf("[TRIP] restored Trip A %.1f km, %.2f L\n",
                      stored.trip.distanceKm,
                      stored.trip.fuelUsedL);
    }
    if (tripPreferences.getBytesLength("tripB") == sizeof(stored) && tripPreferences.getBytes("tripB", &stored, sizeof(stored)) == sizeof(stored) && stored.magic == kStoredTripMagic)
    {
        tripComputer.restoreTripB(stored.trip);
        Serial.printf("[TRIP] restored Trip B %.1f km, %.2f L\n", stored.trip.distanceKm, stored.trip.fuelUsedL);
    }
}

void tickTripComputer(const uint32_t nowMs)
{
    const TripSample sample = currentTripSample(nowMs);
    const double rawBefore=tripComputer.tripA().fuelUsedL;
    tripComputer.tick(nowMs, sample);
    fuelCalibration.record(tripComputer.tripA().fuelUsedL-rawBefore,sample.engineRunning,sample.fuelRateValid,uint32_t(nowMs-lastFuelTickMs));
    lastFuelTickMs=nowMs;
    if(fuelCalibration.state().tracking && sample.engineRunning) fuelCalibrationDirty=true;
    const bool driveJustEnded = lastTripEngineRunning && !sample.engineRunning;
    const bool saveIntervalElapsed = sample.engineRunning &&
                                     static_cast<uint32_t>(nowMs - lastTripSaveMs) >= ProjectConfig::kTripSaveIntervalMs;
    if (driveJustEnded || saveIntervalElapsed)
    {
        saveTripA();
    }
    lastTripEngineRunning = sample.engineRunning;
}

bool resetTripAFromDashboard()
{
    if (vehicleMode != VehicleProfile::Ranger) return false;
    tripComputer.resetTripA();
    const bool saved = saveTripA();
    Serial.println("[TRIP] Trip A reset from dashboard");
    return saved;
}

void appendTripJson(String& json, const char* prefix, const TripAccumulator& trip)
{
    const double averageEconomy = fuelCalibration.corrected(TripComputer::averageEconomyLPer100Km(trip));
    const double averageSpeed = TripComputer::averageSpeedKph(trip);
    const bool rangeReady = trip.distanceKm >= ProjectConfig::kRangeMinimumTripDistanceKm && averageEconomy > 0.0;
    const bool fuelLevelFresh = metricFresh(liveData.fuelLevelPct, millis(), ProjectConfig::kSlowMetricStaleMs);
    const double fuelRemainingL = fuelLevelFresh
                                      ? ProjectConfig::kTankCapacityL * liveData.fuelLevelPct.value / 100.0
                                      : 0.0;
    const double rangeKm = rangeReady && fuelLevelFresh ? fuelRemainingL * 100.0 / averageEconomy : 0.0;

    String key(prefix);
    key += "Distance";
    json += ',';
    appendNumberJson(json, key.c_str(), trip.distanceKm, true, 1);
    key = prefix; key += "ElapsedS";
    json += ',';
    appendNumberJson(json, key.c_str(), trip.elapsedMs / 1000.0, true, 0);
    key = prefix; key += "MovingS";
    json += ',';
    appendNumberJson(json, key.c_str(), trip.movingMs / 1000.0, true, 0);
    key = prefix; key += "FuelUsed";
    json += ',';
    appendNumberJson(json, key.c_str(), fuelCalibration.corrected(trip.fuelUsedL), true, 2);
    key = prefix; key += "AverageEconomy";
    json += ',';
    appendNumberJson(json, key.c_str(), averageEconomy, averageEconomy > 0.0, 1);
    key = prefix; key += "AverageSpeed";
    json += ',';
    appendNumberJson(json, key.c_str(), averageSpeed, averageSpeed >= 0.0, 1);
    key = prefix; key += "Range";
    json += ',';
    appendNumberJson(json, key.c_str(), rangeKm, rangeReady && fuelLevelFresh, 0);
    key = prefix; key += "MaxBoost";
    json += ',';
    appendNumberJson(json, key.c_str(), trip.maxBoostKpa, trip.hasBoost, 1);
    key = prefix; key += "MaxEgt12";
    json += ',';
    appendNumberJson(json, key.c_str(), trip.maxEgt12C, trip.hasEgt12, 0);
    key = prefix; key += "MaxEgt13";
    json += ',';
    appendNumberJson(json, key.c_str(), trip.maxEgt13C, trip.hasEgt13, 0);
    key = prefix; key += "MaxCoolant";
    json += ',';
    appendNumberJson(json, key.c_str(), trip.maxCoolantC, trip.hasCoolant, 1);
    key = prefix; key += "MaxRail";
    json += ',';
    appendNumberJson(json, key.c_str(), trip.maxRailPressureMpa, trip.hasRailPressure, 1);
}

String statusJson()
{
    const uint32_t nowMs = millis();
    const bool can1Traffic = buses[0].lastRxMs != 0 && static_cast<uint32_t>(nowMs - buses[0].lastRxMs) <= ProjectConfig::kLiveMetricStaleMs;
    const bool can2Traffic = buses[1].lastRxMs != 0 && static_cast<uint32_t>(nowMs - buses[1].lastRxMs) <= ProjectConfig::kLiveMetricStaleMs;
    const bool can2DiscoveryComplete = can2DiscoveryPhase == Can2DiscoveryPhase::Complete;
    const bool can2DiscoveryWaiting = can2DiscoveryPhase == Can2DiscoveryPhase::RetryDelay;
    const bool can2GwmDiagnosticLive = can2GwmPresent && can2GwmLastMatchedResponseMs != 0 &&
                                       static_cast<uint32_t>(nowMs - can2GwmLastMatchedResponseMs) < ProjectConfig::kCan2DiscoverySilenceMs;
    const bool can2IpcDiagnosticLive = can2IpcPresent && can2IpcLastMatchedResponseMs != 0 &&
                                       static_cast<uint32_t>(nowMs - can2IpcLastMatchedResponseMs) < ProjectConfig::kCan2DiscoverySilenceMs;
    const bool can2DiagnosticLive = can2GwmDiagnosticLive || can2IpcDiagnosticLive;
    const uint8_t can2ResponderCount = static_cast<uint8_t>((can2GwmPresent ? 1U : 0U) + (can2IpcPresent ? 1U : 0U));

    const TripSample tripSample = currentTripSample(nowMs);
    const double instantEconomy = tripSample.speedValid && tripSample.fuelRateValid &&
                                          tripSample.speedKph >= ProjectConfig::kInstantEconomyMinimumSpeedKph
                                      ? fuelCalibration.corrected(tripSample.fuelRateLph) * 100.0 / tripSample.speedKph
                                      : 0.0;
    const bool fuelRemainingValid = metricFresh(liveData.fuelLevelPct, nowMs, ProjectConfig::kSlowMetricStaleMs);
    const double fuelRemainingL = fuelRemainingValid
                                      ? ProjectConfig::kTankCapacityL * liveData.fuelLevelPct.value / 100.0
                                      : 0.0;

    String json;
    json.reserve(5000);
    json = "{";
    json += "\"can1Started\":" + String(buses[0].started ? "true" : "false");
    json += ",\"can2Started\":" + String(buses[1].started ? "true" : "false");
    json += ",\"can1Traffic\":" + String(can1Traffic ? "true" : "false");
    json += ",\"can2Traffic\":" + String(can2Traffic ? "true" : "false");
    json += ",\"can2Discovering\":" + String(can2DiscoveryInProgress() ? "true" : "false");
    json += ",\"can2DiscoveryComplete\":" + String(can2DiscoveryComplete ? "true" : "false");
    json += ",\"can2DiscoveryWaiting\":" + String(can2DiscoveryWaiting ? "true" : "false");
    json += ",\"can2GwmPresent\":" + String(can2GwmPresent ? "true" : "false");
    json += ",\"can2IpcPresent\":" + String(can2IpcPresent ? "true" : "false");
    json += ",\"can2DiagnosticLive\":" + String(can2DiagnosticLive ? "true" : "false");
    json += ",\"can2ResponderCount\":" + String(static_cast<unsigned int>(can2ResponderCount));
    json += ",\"engineRunning\":" + String(tripSample.engineRunning ? "true" : "false");
    json += ",\"tripDriveActive\":" + String(tripComputer.currentDriveActive() ? "true" : "false");
    json += ",\"tankCapacity\":" + String(ProjectConfig::kTankCapacityL, 0);
    json += ","; appendNumberJson(json, "instantEconomy", instantEconomy, instantEconomy > 0.0, 1);
    json += ","; appendNumberJson(json, "fuelRemaining", fuelRemainingL, fuelRemainingValid, 1);
    json += ","; appendMetricJson(json, "rpm", liveData.rpm, nowMs, ProjectConfig::kLiveMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "speed", liveData.speedKph, nowMs, ProjectConfig::kLiveMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "speedHigh", liveData.pcmHighResolutionSpeedKph, nowMs, ProjectConfig::kLiveMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "boost", liveData.boostKpa, nowMs, ProjectConfig::kLiveMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "map", liveData.mapKpa, nowMs, ProjectConfig::kLiveMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "baro", liveData.baroKpa, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "coolant", liveData.coolantC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "load", liveData.engineLoadPct, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "maf", liveData.mafGps, nowMs, ProjectConfig::kSlowMetricStaleMs, 2);
    json += ","; appendMetricJson(json, "act", liveData.airChargeTempC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendNumberJson(json, "fuelRate", fuelCalibration.corrected(liveData.fuelRateLph.value), metricFresh(liveData.fuelRateLph,nowMs,ProjectConfig::kSlowMetricStaleMs), 2);
    json += ","; appendMetricJson(json, "rail", liveData.fuelRailPressureMpa, nowMs, ProjectConfig::kSlowMetricStaleMs, 2);
    json += ","; appendMetricJson(json, "desiredRail", liveData.desiredFuelPressureMpa, nowMs, ProjectConfig::kSlowMetricStaleMs, 2);
    json += ","; appendMetricJson(json, "dpf", liveData.dpfPct, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "egt12", liveData.egt12C, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "egt13", liveData.egt13C, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "moduleVoltage", liveData.moduleVoltageV, nowMs, ProjectConfig::kSlowMetricStaleMs, 2);
    json += ","; appendMetricJson(json, "intakeAir", liveData.intakeAirC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "fuelLevel", liveData.fuelLevelPct, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "throttle", liveData.throttlePct, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "engineRuntime", liveData.engineRunTimeS, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "distanceMilOn", liveData.distanceMilOnKm, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "commandedEgr", liveData.commandedEgrPct, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "egrError", liveData.egrErrorPct, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "distanceSinceClear", liveData.distanceSinceCodesClearedKm, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "fuelTemp", liveData.fuelTempC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "ambient", liveData.ambientC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "outsideAir", liveData.outsideAirC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "engagedGear", liveData.pcmEngagedGear, nowMs, ProjectConfig::kLiveMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "pcmCoolant", liveData.pcmCoolantC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "pcmRpm", liveData.pcmRpm, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "pcmSpeed", liveData.pcmSpeedKph, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "pcmIntake", liveData.pcmIntakeAirC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "pcmAmbient", liveData.pcmAmbientC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendNumberJson(json, "pcmFuelRate", fuelCalibration.corrected(liveData.pcmFuelRateLph.value), metricFresh(liveData.pcmFuelRateLph,nowMs,ProjectConfig::kSlowMetricStaleMs), 2);
    json += ","; appendMetricJson(json, "tcmSpeedHigh", liveData.tcmHighResolutionSpeedKph, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "commandedGear", liveData.tcmCommandedGear, nowMs, ProjectConfig::kLiveMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "shiftInput", liveData.tcmShiftInputRaw, nowMs, ProjectConfig::kLiveMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "outputShaft", liveData.tcmOutputShaftRpm, nowMs, ProjectConfig::kLiveMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "tcmAtf", liveData.tcmAtfC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "tcmTempSensorVoltage", liveData.tcmTemperatureSensorVoltageV, nowMs, ProjectConfig::kSlowMetricStaleMs, 3);
    json += ","; appendMetricJson(json, "rangeSelector", liveData.tcmRangeSelectorRaw, nowMs, ProjectConfig::kLiveMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "tcmRpm", liveData.tcmRpm, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "tcmSpeed", liveData.tcmSpeedKph, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "tcmVoltage", liveData.tcmSupplyVoltageV, nowMs, ProjectConfig::kSlowMetricStaleMs, 3);
    json += ","; appendMetricJson(json, "batterySoc", liveData.batterySocPct, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "batteryVoltage", liveData.batteryVoltageV, nowMs, ProjectConfig::kSlowMetricStaleMs, 2);
    json += ","; appendMetricJson(json, "batteryCurrent", liveData.batteryCurrentA, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "batteryTemp", liveData.batteryTempC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "odometer", liveData.odometerKm, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "steeringAngle", liveData.steeringWheelAngleDeg, nowMs, ProjectConfig::kLiveMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "cornerLampDim", liveData.cornerLampDashDimActive, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    appendTripJson(json, "drive", tripComputer.currentDrive());
    appendTripJson(json, "tripA", tripComputer.tripA());
    json += "}";
    return json;
}

const char* dtcScanPhaseName()
{
    switch (dtcScan.phase)
    {
    case DtcScanPhase::Scanning:
        return "scanning";
    case DtcScanPhase::Complete:
        return "complete";
    case DtcScanPhase::NotScanned:
        return "notScanned";
    }
    return "notScanned";
}

const char* dtcModuleStateName(const DtcModuleState state)
{
    switch (state)
    {
    case DtcModuleState::Scanning:
        return "scanning";
    case DtcModuleState::NoDtcs:
        return "noDtcs";
    case DtcModuleState::DtcsPresent:
        return "dtcsPresent";
    case DtcModuleState::NoResponse:
        return "noResponse";
    case DtcModuleState::Error:
        return "error";
    case DtcModuleState::NotScanned:
        return "notScanned";
    }
    return "notScanned";
}

String dtcModuleMessage(const DtcModuleResult& result)
{
    switch (result.error)
    {
    case DtcModuleError::NegativeResponse:
        return String(ObdDtc::unsupported(result.negativeResponseCode) ? "Read unsupported: " : "Read rejected: ") +
            ObdDtc::negativeResponseName(result.negativeResponseCode) + " (NRC 0x" + String(result.negativeResponseCode, HEX) + ")";
    case DtcModuleError::MalformedResponse:
        return "The DTC response was malformed";
    case DtcModuleError::TransmitFailed:
        return "The DTC read request could not be transmitted";
    case DtcModuleError::AccessTimeout:
        return "Confirmed module access was not available";
    case DtcModuleError::ResponsePendingTimeout:
        return "The module response-pending limit was reached";
    case DtcModuleError::TransportTimeout:
        return "Incomplete ISO-TP response; consecutive frame timed out";
    case DtcModuleError::Overflow:
        return "Response exceeds the 256-byte transport limit; read incomplete";
    case DtcModuleError::Cancelled:
        return "Read cancelled; previous saved baseline retained";
    case DtcModuleError::None:
        break;
    }
    if (result.state == DtcModuleState::NoResponse)
    {
        return "No response received";
    }
    if (result.state == DtcModuleState::NoDtcs)
    {
        return "No DTCs reported";
    }
    return "";
}

// Escape reference text at the JSON boundary (quotes, slashes and controls).
void appendDtcJsonText(String& json, const char* text)
{
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(text); *p; ++p)
    {
        if (*p == '"' || *p == '\\')
        {
            json += '\\';
            json += static_cast<char>(*p);
        }
        else if (*p < 0x20)
        {
            char escaped[7];
            std::snprintf(escaped, sizeof(escaped), "\\u%04X", *p);
            json += escaped;
        }
        else json += static_cast<char>(*p);
    }
}

String dtcScanJson(const StoredDtcBaseline* saved)
{
    const DtcScanContext& context = saved ? saved->context : dtcContext;
    String json;
    size_t reserveBytes = 4096;
    for (size_t i = 0; i < FordPx2Profile::ModuleCount; ++i)
    {
        const size_t count = saved ? saved->modules[i].dtcCount : dtcResults[i].report.storedCount;
        const size_t rawLength = saved ? saved->modules[i].rawLength : dtcResults[i].report.rawLength;
        reserveBytes += 512 + count * 80 + rawLength * 3;
        DtcReport restored;
        if (saved) parseDtcReport(saved->modules[i].raw, rawLength, restored);
        const DtcReport& report = saved ? restored : dtcResults[i].report;
        for (size_t j = 0; j < report.storedCount; ++j)
        {
            const DtcDescription description = lookupDtcDescription(report.records[j]);
            reserveBytes += 40 + std::strlen(dtcDescriptionSourceName(description.source));
            for (const unsigned char* p = reinterpret_cast<const unsigned char*>(description.text); *p; ++p)
                reserveBytes += *p < 0x20 ? 6 : (*p == '"' || *p == '\\') ? 2 : 1;
        }
    }
    if (!json.reserve(reserveBytes))
        return "{\"phase\":\"error\",\"available\":false,\"message\":\"Insufficient memory to display scan\"}";
    json = "{\"phase\":\"";
    json += saved ? "complete" : dtcScanPhaseName();
    json += "\",\"completed\":" + String(static_cast<unsigned int>(saved ? FordPx2Profile::ModuleCount : dtcScan.completed));
    json += ",\"total\":" + String(static_cast<unsigned int>(FordPx2Profile::ModuleCount));
    json += ",\"moduleIndex\":" + String((!saved && dtcScanActive()) ? static_cast<unsigned int>(dtcScan.currentIndex + 1U) : 0U);
    json += ",\"currentModule\":\"";
    if ((!saved && dtcScanActive()))
    {
        json += FordPx2Profile::Modules[dtcScan.currentIndex].route.name;
    }
    json += "\",\"message\":\"" + String(saved ? "Latest successful scan (saved)" : dtcSaveMessage) + "\"";
    json += ",\"vehicleProfile\":\"Ford PX2\",\"sessionId\":\"" + String(context.sessionId) + "\"";
    json += ",\"startedMs\":" + String(context.startedMs);
    json += ",\"epochSeconds\":" + (context.epochSeconds ? String(static_cast<unsigned long>(context.epochSeconds)) : String("null"));
    json += ",\"engineState\":\"" + String(!context.rpmAvailable ? "unknown" : context.rpm > 0 ? "running" : "stopped") + "\"";
    json += ",\"rpm\":" + (context.rpmAvailable ? String(context.rpm, 0) : String("null"));
    json += ",\"odometerKm\":" + (context.odometerAvailable ? String(context.odometerKm, 1) : String("null"));
    json += ",\"busStates\":[";
    for (size_t i = 0; i < 2; ++i)
    {
        if (i) json += ',';
        json += "{\"bus\":" + String(i + 1) + ",\"started\":" + String(context.canStarted[i] ? "true" : "false");
        json += ",\"lastRxMs\":" + String(context.canLastRxMs[i]);
        json += ",\"txErrors\":" + String(context.canTxErrors[i]);
        json += ",\"timeouts\":" + String(context.canTimeouts[i]) + "}";
    }
    json += "],\"modules\":[";

    for (size_t moduleIndex = 0; moduleIndex < FordPx2Profile::ModuleCount; ++moduleIndex)
    {
        if (moduleIndex != 0)
        {
            json += ',';
        }
        const ConfirmedModuleAccess& module = FordPx2Profile::Modules[moduleIndex];
        DtcModuleResult restored;
        if (saved)
        {
            const auto& stored = saved->modules[moduleIndex];
            parseDtcReport(stored.raw, stored.rawLength, restored.report);
            restored.state = stored.dtcCount ? DtcModuleState::DtcsPresent : DtcModuleState::NoDtcs;
            restored.completedMs = stored.completedMs;
        }
        const DtcModuleResult& result = saved ? restored : dtcResults[moduleIndex];
        json += "{\"moduleName\":\"";
        json += saved ? saved->modules[moduleIndex].shortName : module.route.name;
        json += "\",\"fullName\":\"";
        json += saved ? saved->modules[moduleIndex].fullName : module.fullName;
        json += "\",\"state\":\"";
        json += dtcModuleStateName(result.state);
        json += "\",\"dtcCount\":" + String(static_cast<unsigned int>(result.report.reportedCount));
        json += ",\"truncated\":" + String(result.report.truncated ? "true" : "false");
        json += ",\"message\":\"";
        json += dtcModuleMessage(result);
        json += "\",\"bus\":" + String(static_cast<unsigned int>(module.route.bus) + 1);
        json += ",\"requestId\":\"0x" + String(module.route.requestId, HEX) + "\"";
        json += ",\"responseId\":\"0x" + String(module.route.responseId, HEX) + "\"";
        json += ",\"completedMs\":" + String(result.completedMs);
        json += ",\"availabilityMask\":" + String(result.report.availabilityMask);
        json += ",\"requestStatusMask\":" + String(DtcProtocol::kConfirmedStatusMask);
        json += ",\"negativeResponseCode\":" + String(result.negativeResponseCode);
        json += ",\"negativeResponseName\":\"" + String(ObdDtc::negativeResponseName(result.negativeResponseCode)) + "\"";
        json += ",\"readUnsupported\":" + String(result.error == DtcModuleError::NegativeResponse &&
            ObdDtc::unsupported(result.negativeResponseCode) ? "true" : "false");
        json += ",\"rawResponse\":\"";
        for (size_t i = 0; i < result.report.rawLength; ++i)
        {
            char byte[4];
            std::snprintf(byte, sizeof(byte), "%02X", result.report.rawResponse[i]);
            if (i) json += ' ';
            json += byte;
        }
        json += "\",\"dtcs\":[";

        for (size_t recordIndex = 0; recordIndex < result.report.storedCount; ++recordIndex)
        {
            if (recordIndex != 0)
            {
                json += ',';
            }
            const DtcRecord& record = result.report.records[recordIndex];
            char code[9] = {};
            char raw[12] = {};
            formatDtcCode(record, code, sizeof(code));
            formatDtcRaw(record, raw, sizeof(raw));
            json += "{\"code\":\"";
            json += code;
            const DtcDescription description = lookupDtcDescription(record);
            json += "\",\"description\":\"";
            appendDtcJsonText(json, description.text);
            json += "\",\"descriptionSource\":\"";
            json += dtcDescriptionSourceName(description.source);
            json += "\",\"status\":\"";
            char status[5] = {};
            std::snprintf(status, sizeof(status), "0x%02X", record.status);
            json += status;
            json += "\",\"raw\":\"";
            json += raw;
            json += "\",\"statusByte\":" + String(record.status) + "}";
        }
        json += "]}";
    }
    json += "],\"respondingModules\":[";
    bool separator = false;
    for (size_t i = 0; i < FordPx2Profile::ModuleCount; ++i)
    {
        const auto state = dtcResults[i].state;
        if (!saved && state != DtcModuleState::NoDtcs && state != DtcModuleState::DtcsPresent &&
            dtcResults[i].report.rawLength == 0) continue;
        if (separator) json += ',';
        separator = true;
        json += "\"" + String(FordPx2Profile::Modules[i].route.name) + "\"";
    }
    json += "],\"nonRespondingModules\":[";
    separator = false;
    if (!saved) for (size_t i = 0; i < FordPx2Profile::ModuleCount; ++i)
    {
        if (dtcResults[i].state != DtcModuleState::NoResponse &&
            !(dtcResults[i].state == DtcModuleState::Error && dtcResults[i].report.rawLength == 0)) continue;
        if (separator) json += ',';
        separator = true;
        json += "\"" + String(FordPx2Profile::Modules[i].route.name) + "\"";
    }
    json += "]}";
    return json;
}

String dtcStatusJson()
{
    return dtcScanJson(nullptr);
}

bool loadDtcBaseline(Preferences& storage, StoredDtcBaseline& scan)
{
    return storage.getBytesLength("latest") == sizeof(scan) &&
        storage.getBytes("latest", &scan, sizeof(scan)) == sizeof(scan) && validDtcBaseline(scan);
}

String savedDtcJson()
{
    std::unique_ptr<StoredDtcBaseline> scan(new (std::nothrow) StoredDtcBaseline{});
    if (!scan) return "{\"available\":false,\"message\":\"Insufficient memory to load baseline\"}";
    Preferences storage;
    if (!storage.begin("greatscan-dtc", true))
        return "{\"available\":false,\"message\":\"No saved baseline available\"}";
    const bool valid = loadDtcBaseline(storage, *scan);
    storage.end();
    if (!valid) return "{\"available\":false,\"message\":\"No valid saved baseline available\"}";
    return dtcScanJson(scan.get());
}

bool cancelDiagnosticScan();
bool setVehicleMode(VehicleProfile::Mode mode);
void handleDisplayControl(const DisplayControl::Request& request, DisplayControl::Response& out)
{
    using namespace DisplayControl;
    if(fuelAction(request.action)) {
        const char* message="Fuel calibration status";
        if(request.action==QueryFuel) out.accepted=1;
        else if(vehicleMode!=VehicleProfile::Ranger) message="Fuel calibration requires Ranger mode";
        else if(currentTripSample(millis()).engineRunning) message="Stop the engine before recording a full fill";
        else {
            auto proposed=fuelCalibration;
            bool allowed=true;
            if(request.action==BeginFuelFill) {proposed.beginFull();message="Full tank recorded / drive before next full fill";}
            else if(request.action==ResetFuel) {proposed.reset();message="Fuel correction reset to 1.000x";}
            else {
                const auto result=proposed.apply(float(request.module|(unsigned(request.saved)<<8))/10);
                allowed=result==FuelCalibration::Result::Applied;message=FuelCalibration::message(result);
            }
            if(allowed) {
                if(saveFuelCalibration(proposed.state())) {fuelCalibration=proposed;fuelCalibrationDirty=false;out.accepted=1;}
                else message="Could not save calibration / previous setting retained";
            }
        }
        fuelSnapshot(fuelCalibration.state(),out);snprintf(out.message,sizeof(out.message),"%s",message);return;
    }
    if (request.action == StartVin) {
        out.accepted=startVinRead();
        snprintf(out.message,sizeof(out.message),"%s",out.accepted?"VIN read started / ignition ON":"Busy or CAN1 unavailable; retry after scan");return;
    }
    if (request.action == QueryVin) { DisplayControl::vinSnapshot(vinReader,out);return; }
    if (request.action == SetVehicleMode) {
        out.accepted=setVehicleMode(static_cast<VehicleProfile::Mode>(request.module));
        out.current=static_cast<uint8_t>(vehicleMode);out.available=1;
        snprintf(out.message,sizeof(out.message),"%s",out.accepted ? (vehicleMode==VehicleProfile::GenericObd ? "Generic OBD mode saved" : "Ranger mode saved") : "Mode unchanged; could not save selection");
        return;
    }
    if (request.action == StartObdScan) {
        out.accepted=startObdScan();
        snprintf(out.message,sizeof(out.message),"%s",out.accepted ? "Read-only OBD scan started" : "Busy or CAN1 unavailable; retry after scan/export/cooldown");
        return;
    }
    if (request.action == CancelScan) {
        cancelDiagnosticScan(); out.accepted=1;
        snprintf(out.message,sizeof(out.message),"Scans stopped; completed results and saved Ford baseline retained");
        return;
    }
    if (request.action == QueryObd) {
        DisplayControl::obdSnapshot(obdReader,DisplayControl::contextFrom(obdContext),request.module,out);
        snprintf(out.message,sizeof(out.message),"%s; trace %u frames / %lu dropped",
            dtcScanActive()?"Ford scan running":obdReader.active()?"OBD scan running":obdReader.cancelled()?"OBD scan cancelled":obdReader.hasScan()?"OBD scan complete":"No OBD scan yet",
            static_cast<unsigned>(diagnosticTrace.size()),static_cast<unsigned long>(diagnosticTrace.dropped()));
        return;
    }
    if (request.action == ResetTrip || request.action == ResetTripB) {
        if (vehicleMode != VehicleProfile::Ranger) {snprintf(out.message,sizeof(out.message),"Trip reset requires Ranger mode");return;}
        if (request.action == ResetTripB) { tripComputer.resetTripB(); out.accepted=saveTripA(); }
        else out.accepted=resetTripAFromDashboard();
        snprintf(out.message,sizeof(out.message),"%s",out.accepted ? (request.action==ResetTripB ? "Trip B reset" : "Trip A reset") : "Reset in RAM; saving failed");
        return;
    }
    if (request.action == StartScan) {
        out.accepted=startDtcScanFromDashboard();
        snprintf(out.message,sizeof(out.message),"%s",out.accepted ? "Read-only scan started" : vehicleMode!=VehicleProfile::Ranger ? "Ford scan requires Ranger mode" : "Busy; retry after scan/export/cooldown");
        return;
    }
    out.accepted=1;
    if (vehicleMode != VehicleProfile::Ranger && !request.saved) {
        snprintf(out.message,sizeof(out.message),"Ford scans require Ranger mode. Use the OBD DTC page for other makes.");
        return;
    }
    std::unique_ptr<StoredDtcBaseline> saved;
    if (request.saved) {
        saved.reset(new (std::nothrow) StoredDtcBaseline{});
        Preferences storage;
        const bool opened=saved && storage.begin("greatscan-dtc",true);
        const bool valid=opened && loadDtcBaseline(storage,*saved);
        if (opened) storage.end();
        if (!valid) {
            snprintf(out.message,sizeof(out.message),"No valid saved baseline available");
            return;
        }
    }
    out.available=1;
    out.context=DisplayControl::contextFrom(saved ? saved->context : dtcContext);
    out.phase=saved ? 2 : static_cast<uint8_t>(dtcScan.phase);
    out.completed=saved ? FordPx2Profile::ModuleCount : dtcScan.completed;
    out.current=dtcScanActive() ? dtcScan.currentIndex : 0;
    snprintf(out.message,sizeof(out.message),"%s",saved ? "Latest successful scan (saved)" : dtcSaveMessage);
    for (size_t i=0;i<FordPx2Profile::ModuleCount;++i) {
        auto& m=out.modules[i];
        if (saved) { m.state=saved->modules[i].dtcCount ? 3:2; m.count=saved->modules[i].dtcCount; }
        else {
            const auto& value=dtcResults[i];
            m.state=static_cast<uint8_t>(value.state); m.error=static_cast<uint8_t>(value.error);
            m.nrc=value.negativeResponseCode; m.count=value.report.reportedCount; m.truncated=value.report.truncated;
        }
    }
    const size_t index=request.module;
    out.rawLength=saved ? saved->modules[index].rawLength : dtcResults[index].report.rawLength;
    out.completedMs=saved ? saved->modules[index].completedMs : dtcResults[index].completedMs;
    memcpy(out.raw,saved ? saved->modules[index].raw : dtcResults[index].report.rawResponse,out.rawLength);
}

bool cancelDiagnosticScan()
{
    const uint32_t nowMs = millis();
    const bool wasActive = dtcScanActive() || obdReader.active() || vinReader.active() || diagnosticExportActive;
    diagnosticExportActive = false;
    if (dtcScanActive()) {
        for (size_t i = dtcScan.currentIndex; i < FordPx2Profile::ModuleCount; ++i) {
            dtcResults[i].state = DtcModuleState::Error;
            dtcResults[i].error = DtcModuleError::Cancelled;
            dtcResults[i].completedMs = nowMs;
        }
        for (size_t i = 0; i < 2; ++i)
            if (pending[i].kind == RequestKind::ReadDtc) clearPending(i == 0 ? CanBus::Can1 : CanBus::Can2);
        // Keep the existing display wire values. completed remains the actual number read.
        dtcScan.phase = DtcScanPhase::Complete;
        dtcSavePending = false;
        dtcSaveMessage = "Scan cancelled; previous saved baseline retained";
    }
    obdReader.cancel(nowMs);vinReader.cancel();
    if (wasActive) {
        diagnosticTrace.stop();
        diagnosticCooldown = true;
        diagnosticResumeMs = nowMs;
    }
    return wasActive;
}

bool setVehicleMode(VehicleProfile::Mode mode)
{
    if (!VehicleProfile::valid(mode)) return false;
    if (mode==vehicleMode) return true;
    Preferences storage;
    if (!storage.begin("greatscan-mode",false)) return false;
    const bool saved=storage.putUChar("mode",mode)==1 && storage.getUChar("mode",255)==mode;
    storage.end(); if (!saved) return false;
    cancelDiagnosticScan();
    if (vehicleMode==VehicleProfile::Ranger) {
        if(fuelCalibration.state().tracking) {fuelCalibration.invalidate();fuelCalibrationDirty=true;}
        saveTripA();
    }
    vehicleMode=mode;
    // Retire pending transport and queued frames before acknowledging the new mode.
    clearPending(CanBus::Can1);clearPending(CanBus::Can2);
    twai_stop();twai_driver_uninstall();buses[0].started=false;
    parkCan2();
    liveData={};obdReader.clear();vinReader.clear();obdContext={};
    diagnosticTrace.start(millis());diagnosticTrace.stop();diagnosticTraceKind="mode-switch";
    diagnosticCooldown=false;dtcSavePending=false;
    for (auto& session:sessions) {session.active=false;session.lastAttemptMs=0;session.lastTesterPresentMs=0;}
    for (auto& item:pollItems) item.lastRequestMs=0;
    for (auto& scheduler:pollSchedulers) scheduler=PollScheduler{};
    buses[0].lastTxMs=buses[0].lastRxMs=0;buses[1].lastTxMs=buses[1].lastRxMs=0;
    tripComputer.begin(millis());lastTripEngineRunning=false;
    Serial.printf("[CAN1] %s after mode change\n",startCan1()?"started":"FAILED");
    if (mode==VehicleProfile::Ranger) {
        bdycmWakePhase=BdycmWakePhase::Start;bdycmAccessReady=false;
        Serial.printf("[CAN2] %s after mode change\n",startCan2()?"started":"FAILED");
        beginCan2Discovery(millis());
    }
    Serial.printf("[VEHICLE] %s mode saved\n",VehicleProfile::name(mode));
    return true;
}

String diagnosticHex(const uint8_t* bytes, size_t count)
{
    String value;
    value.reserve(count * 3);
    for (size_t i = 0; i < count; ++i) {
        char hexByte[4];
        snprintf(hexByte, sizeof(hexByte), "%02X", bytes[i]);
        if (i) value += ' ';
        value += hexByte;
    }
    return value;
}

String obdStatusJson()
{
    String json;
    json.reserve(12000);
    json = "{\"phase\":\"";
    json += obdReader.active() ? "scanning" : obdReader.cancelled() ? "cancelled" : obdReader.hasScan() ? "complete" : "notScanned";
    json += "\",\"startedMs\":" + String(obdReader.startedMs());
    json += ",\"completedModes\":" + String(static_cast<unsigned>(obdReader.completedModes()));
    json += ",\"currentMode\":" + String(obdReader.currentMode());
    json += ",\"bus\":1,\"functionalRequestId\":\"0x7DF\",\"modules\":[";
    for (size_t ecu = 0; ecu < ObdDtc::EcuCount; ++ecu) {
        if (ecu) json += ',';
        json += "{\"moduleName\":\"";
        json += vehicleMode==VehicleProfile::GenericObd ? "OBD ECU" : ecu == 0 ? "PCM" : ecu == 1 ? "TCM" : "OBD responder";
        json += "\",\"responseId\":\"0x" + String(0x7E8 + ecu, HEX) + "\",\"physicalRequestId\":\"0x" + String(0x7E0 + ecu, HEX) + "\",\"results\":[";
        for (size_t mode = 0; mode < ObdDtc::ModeCount; ++mode) {
            const auto& report = obdReader.report(ecu, mode);
            if (mode) json += ',';
            json += "{\"mode\":" + String(ObdDtc::Modes[mode]) + ",\"category\":\"" + ObdDtc::category(ObdDtc::Modes[mode]);
            json += "\",\"state\":\"" + String(ObdDtc::stateName(report.state));
            json += "\",\"negativeResponseCode\":" + String(report.nrc) + ",\"negativeResponseName\":\"" + ObdDtc::negativeResponseName(report.nrc);
            json += "\",\"completedMs\":" + String(report.completedMs);
            json += ",\"reportedCount\":" + String(report.reportedCount);
            json += ",\"rawResponse\":\"" + diagnosticHex(report.raw, report.rawLength) + "\",\"codes\":[";
            for (size_t i = 0; i < report.count; ++i) {
                if (i) json += ',';
                char code[6];
                ObdDtc::formatCode(report.codes[i], code, sizeof(code));
                json += "\"" + String(code) + "\"";
            }
            json += "]}";
        }
        json += "]}";
    }
    json += "],\"traceGeneration\":" + String(diagnosticTrace.generation());
    json += ",\"traceDroppedFrames\":" + String(diagnosticTrace.dropped()) + "}";
    return json;
}

String diagnosticTraceCsv()
{
    // A snapshot of the newest 512 diagnostic frames; response body is bounded.
    String csv;
    csv.reserve(diagnosticTrace.size() * 85 + 200);
    csv = "# kind=" + String(diagnosticTraceKind) + ",generation=" + String(diagnosticTrace.generation()) + ",started_ms=" + String(diagnosticTrace.startedMs()) +
        ",dropped_frames=" + String(diagnosticTrace.dropped()) + ",active=" + String(diagnosticTrace.active()) + "\n";
    csv += "sequence,uptime_ms,bus,direction,can_id,dlc,data\n";
    for (size_t i = 0; i < diagnosticTrace.size(); ++i) {
        const auto& frame = diagnosticTrace.at(i);
        const char* direction = frame.direction == DiagnosticTrace::Direction::Rx ? "RX" :
            frame.direction == DiagnosticTrace::Direction::Tx ? "TX" : "TX_FAILED";
        csv += String(frame.sequence) + ',' + String(frame.uptimeMs) + ',' + String(frame.bus) + ',' + direction +
            ",0x" + String(frame.id, HEX) + ',' + String(frame.length) + ',' + diagnosticHex(frame.data, frame.length) + '\n';
    }
    return csv;
}

void tickDiagnosticConsole()
{
    static char command[48] = {};
    static size_t used = 0;
    static bool commandOverflow = false;
    static uint8_t exportKind = 0;
    static size_t exportIndex = 0;
    static size_t exportRecordIndex = 0;
    static uint32_t exportLastProgressMs = 0;
    if (diagnosticExportActive && static_cast<uint32_t>(millis() - exportLastProgressMs) >= 10000U) {
        diagnosticExportActive = false; // A disconnected monitor must not lock out display scans.
        if (Serial.availableForWrite() >= 64) Serial.println("DTC_EXPORT_ABORTED,serial_timeout");
    }
    // Emit one independently identifiable line per loop; ordinary boot/CAN logs can coexist.
    if (diagnosticExportActive && Serial.availableForWrite() >= 64) {
        exportLastProgressMs = millis();
        if (exportKind == 1 && exportIndex < diagnosticTrace.size()) {
            const auto& f = diagnosticTrace.at(exportIndex++);
            const char* direction = f.direction == DiagnosticTrace::Direction::Rx ? "RX" : f.direction == DiagnosticTrace::Direction::Tx ? "TX" : "TX_FAILED";
            Serial.printf("DTC_FRAME,%lu,%lu,%u,%s,%03lX,%u,%s\n", static_cast<unsigned long>(f.sequence),
                static_cast<unsigned long>(f.uptimeMs), f.bus, direction, static_cast<unsigned long>(f.id), f.length,
                diagnosticHex(f.data, f.length).c_str());
        } else if (exportKind == 2 && exportIndex < FordPx2Profile::ModuleCount + ObdDtc::EcuCount * ObdDtc::ModeCount) {
            const size_t i = exportIndex;
            if (i < FordPx2Profile::ModuleCount) {
                const auto& module = FordPx2Profile::Modules[i];
                const auto& result = dtcResults[i];
                if (exportRecordIndex == 0) {
                    Serial.printf("DTC_UDS,%s,CAN%u,%03lX,%s,%s,completed_ms=%lu,raw=%s\n", module.route.name,
                        static_cast<unsigned>(module.route.bus) + 1, static_cast<unsigned long>(module.route.responseId),
                        dtcModuleStateName(result.state), dtcModuleMessage(result).c_str(),
                        static_cast<unsigned long>(result.completedMs),
                        diagnosticHex(result.report.rawResponse, result.report.rawLength).c_str());
                } else {
                    char code[9], flags[300];
                    const auto& record = result.report.records[exportRecordIndex - 1];
                    formatDtcCode(record, code, sizeof(code));
                    formatDtcStatus(record.status, result.report.availabilityMask, flags, sizeof(flags));
                    Serial.printf("DTC_CODE,%s,%s,%s\n", module.route.name, code, flags);
                }
                if (++exportRecordIndex > result.report.storedCount) { ++exportIndex; exportRecordIndex = 0; }
            } else {
                ++exportIndex;
                const size_t flat = i - FordPx2Profile::ModuleCount;
                const auto& report = obdReader.report(flat / ObdDtc::ModeCount, flat % ObdDtc::ModeCount);
                String codes;
                for (size_t j = 0; j < report.count; ++j) {
                    char code[6]; ObdDtc::formatCode(report.codes[j], code, sizeof(code));
                    if (j) codes += ' ';
                    codes += code;
                }
                Serial.printf("DTC_OBD,CAN1,%03X,%s,%s,nrc=%02X/%s,completed_ms=%lu,codes=%s,raw=%s\n",
                    static_cast<unsigned>(0x7E8 + flat / ObdDtc::ModeCount),
                    ObdDtc::category(ObdDtc::Modes[flat % ObdDtc::ModeCount]), ObdDtc::stateName(report.state),
                    report.nrc, ObdDtc::negativeResponseName(report.nrc), static_cast<unsigned long>(report.completedMs), codes.c_str(), diagnosticHex(report.raw, report.rawLength).c_str());
            }
        } else {
            diagnosticExportActive = false;
            Serial.println("DTC_EXPORT_END");
        }
    }
    for (unsigned budget = 0; budget < 32 && Serial.available(); ++budget) {
        const char ch = static_cast<char>(Serial.read());
        if (ch == '\r') continue;
        if (ch != '\n') {
            if (used + 1 < sizeof(command)) command[used++] = ch;
            else commandOverflow = true;
            continue;
        }
        command[used] = 0;
        if (commandOverflow) Serial.println("[DTC] Command too long");
        else if (strcmp(command, "vehicle generic") == 0 || strcmp(command, "vehicle ranger") == 0) {
            const auto mode=strcmp(command,"vehicle generic")==0?VehicleProfile::GenericObd:VehicleProfile::Ranger;
            Serial.println(setVehicleMode(mode)?"[VEHICLE] Selection saved":"[VEHICLE] Mode unchanged; saving failed");
        }
        else if (strcmp(command, "vehicle status") == 0) Serial.printf("[VEHICLE] %s; CAN1=%u CAN2=%u last_tx_ms=%lu\n",VehicleProfile::name(vehicleMode),buses[0].started,buses[1].started,static_cast<unsigned long>(buses[0].lastTxMs));
        else if (strcmp(command, "fuel status") == 0) Serial.printf("[FUEL] correction=%.3fx tracking=%u raw_since_full=%.2f L incomplete=%u\n",fuelCalibration.state().factor,fuelCalibration.state().tracking,fuelCalibration.state().rawSinceFullL,fuelCalibration.state().incomplete);
        else if (strcmp(command, "dtc ford") == 0) Serial.println(startDtcScanFromDashboard() ? "[DTC] Ford scan accepted" : "[DTC] Busy or not in Ranger mode");
        else if (strcmp(command, "vin read") == 0) Serial.println(startVinRead()?"[VIN] Read accepted":"[VIN] Busy or CAN1 unavailable");
        else if (strcmp(command, "vin status") == 0) Serial.printf("[VIN] %s %s source=%03lX\n",ObdVin::stateName(vinReader.state()),vinReader.vin(),static_cast<unsigned long>(vinReader.sourceId()));
        else if (strcmp(command, "dtc obd") == 0) Serial.println(startObdScan() ? "[DTC] OBD scan accepted" : "[DTC] Busy or CAN1 unavailable");
        else if (strcmp(command, "dtc cancel") == 0) Serial.println(cancelDiagnosticScan() ? "[DTC] Cancelled" : "[DTC] No scan running");
        else if (strcmp(command, "dtc status") == 0) Serial.printf("[DTC] Ford=%s %u/14 OBD=%s %u/3 mode=%02X trace=%u dropped=%lu\n",
            dtcScanPhaseName(), static_cast<unsigned>(dtcScan.completed), obdReader.active() ? "scanning" : obdReader.cancelled() ? "cancelled" : obdReader.hasScan() ? "complete" : "notScanned",
            static_cast<unsigned>(obdReader.completedModes()), obdReader.currentMode(), static_cast<unsigned>(diagnosticTrace.size()), static_cast<unsigned long>(diagnosticTrace.dropped()));
        else if (strcmp(command, "dtc log") == 0 || strcmp(command, "dtc results") == 0) {
            if (dtcScanActive() || obdReader.active() || vinReader.active() || diagnosticExportActive) Serial.println("[DTC] Finish or cancel the scan/export first");
            else {
                exportKind = strcmp(command, "dtc log") == 0 ? 1 : 2;
                exportIndex = 0;
                exportRecordIndex = 0;
                diagnosticExportActive = true;
                exportLastProgressMs = millis();
                Serial.printf("DTC_EXPORT_BEGIN,kind=%s,generation=%lu,started_ms=%lu,dropped_frames=%lu,ford_started_ms=%lu,obd_started_ms=%lu\n",
                    diagnosticTraceKind, static_cast<unsigned long>(diagnosticTrace.generation()), static_cast<unsigned long>(diagnosticTrace.startedMs()),
                    static_cast<unsigned long>(diagnosticTrace.dropped()), static_cast<unsigned long>(dtcContext.startedMs), static_cast<unsigned long>(obdReader.startedMs()));
            }
        } else if (used) Serial.println("[DTC] Commands: dtc ford | dtc obd | dtc status | dtc cancel | dtc results | dtc log | vehicle generic | vehicle ranger | vehicle status");
        used = 0; commandOverflow = false;
    }
}

void tickObdDiagnostics(uint32_t nowMs)
{
    const bool wasVinActive=vinReader.active();
    vinReader.tick(nowMs,sendObdFrame,nullptr,false);
    if(wasVinActive && !vinReader.active()) {
        diagnosticTrace.stop();diagnosticCooldown=true;diagnosticResumeMs=nowMs;
        Serial.printf("[VIN] %s %s\n",ObdVin::stateName(vinReader.state()),vinReader.vin());
    }
    const bool wasActive = obdReader.active();
    obdReader.tick(nowMs, sendObdFrame, nullptr, false);
    if (wasActive && !obdReader.active()) {
        diagnosticTrace.stop();
        diagnosticCooldown = true;
        diagnosticResumeMs = nowMs;
        Serial.println("[DTC OBD] Complete. Use dtc results and dtc log to export.");
    }
    if (diagnosticCooldown && static_cast<uint32_t>(nowMs - diagnosticResumeMs) >= 400U) diagnosticCooldown = false;
}

void saveDtcBaseline()
{
    dtcSavePending = false;
    if (dtcScan.phase != DtcScanPhase::Complete || dtcScan.completed != FordPx2Profile::ModuleCount)
    {
        dtcSaveMessage = "Incomplete scan; previous good baseline retained";
        return;
    }
    for (const auto& result : dtcResults)
    {
        if ((result.state != DtcModuleState::NoDtcs && result.state != DtcModuleState::DtcsPresent) ||
            result.report.truncated || result.report.storedCount != result.report.reportedCount)
        {
            dtcSaveMessage = "Incomplete scan; previous good baseline retained";
            return;
        }
    }
    std::unique_ptr<StoredDtcBaseline> scan(new (std::nothrow) StoredDtcBaseline{});
    if (!scan) { dtcSaveMessage = "Save failed: insufficient memory"; return; }
    scan->context = dtcContext;
    scan->completedMs = millis();
    for (size_t i = 0; i < FordPx2Profile::ModuleCount; ++i)
    {
        auto& stored = scan->modules[i];
        const auto& result = dtcResults[i];
        const auto& module = FordPx2Profile::Modules[i];
        std::snprintf(stored.shortName, sizeof(stored.shortName), "%s", module.route.name);
        std::snprintf(stored.fullName, sizeof(stored.fullName), "%s", module.fullName);
        stored.bus = static_cast<uint8_t>(module.route.bus);
        stored.requestId = module.route.requestId;
        stored.responseId = module.route.responseId;
        stored.completedMs = result.completedMs;
        stored.dtcCount = result.report.reportedCount;
        stored.rawLength = result.report.rawLength;
        std::memcpy(stored.raw, result.report.rawResponse, stored.rawLength);
    }
    scan->checksum = dtcBaselineChecksum(*scan);
    if (!validDtcBaseline(*scan)) { dtcSaveMessage = "Invalid scan; previous baseline retained"; return; }
    Preferences storage;
    if (!storage.begin("greatscan-dtc", false)) { dtcSaveMessage = "Baseline storage unavailable"; return; }
    // A single NVS blob replacement is committed by Preferences. Never remove the
    // previous key first, and never format/erase NVS on storage failure.
    const uint32_t expectedChecksum = scan->checksum;
    const bool written = storage.putBytes("latest", scan.get(), sizeof(*scan)) == sizeof(*scan);
    const bool verified = written && loadDtcBaseline(storage, *scan) && scan->checksum == expectedChecksum;
    storage.end();
    dtcSaveMessage = verified ? "Latest successful scan saved" : "Baseline save failed; check storage";
    Serial.printf("[DTC BASELINE] %s (%u bytes)\n", dtcSaveMessage, static_cast<unsigned int>(sizeof(*scan)));
}

}

void setupGreatScan()
{
    Serial.begin(115200);
    delay(500);
    Serial.println();
    Serial.println("[BOOT] GreatScan 3.5 V2");
    loadVehicleMode();
    Serial.printf("[VEHICLE] Startup mode: %s\n",VehicleProfile::name(vehicleMode));
    if (vehicleMode==VehicleProfile::Ranger) {
    Serial.println("[BOOT] Fixed routing: PCM/TCM=CAN1, confirmed 11-module map=CAN2");
    Serial.println("[BOOT] CAN2 discovery: proven functional 7DF C104 -> 0202 gateway handshake");
    Serial.println("[BOOT] Physical GWM/IPC sessions start only after functional discovery");
    Serial.println("[BOOT] BdyCM 726->72E remains on CAN1 after proven C104 wake/session 01");
    Serial.println("[BOOT] Confirmed PID/DID gauges only; raw test DIDs removed");
    Serial.printf("[BOOT] Boost: priority MAP poll %lu ms; display telemetry %lu ms\n",
                  static_cast<unsigned long>(ProjectConfig::kBoostPollMs),
                  static_cast<unsigned long>(Telemetry::IntervalMs));
    Serial.println("[BOOT] Trip computer: This Drive + persistent Trip A, 80 L tank");
    Serial.println("[BOOT] Read-only DTC scan: fixed PX2 profile, UDS 19 02 8F; clearing is not present");
    } else Serial.println("[BOOT] Generic OBD: CAN1 11-bit/500 kbit/s; idle until a requested fault read");
    Serial.println("[BOOT] USB commands: dtc ford | dtc obd | dtc status | dtc cancel | dtc results | dtc log");
    Serial.println("[BOOT] Vehicle mode: vehicle generic | vehicle ranger | vehicle status");

    beginTripComputer(millis());

    Serial.printf("[CAN1] %s at 500 kbit/s\n", startCan1() ? "started" : "FAILED");
    if (vehicleMode==VehicleProfile::Ranger) {
        Serial.printf("[CAN2] %s at 500 kbit/s\n", startCan2() ? "started" : "FAILED");
        beginCan2Discovery(millis());
    } else parkCan2();

    if (ProjectConfig::kEnablePhoneDashboard && dashboard.begin(statusJson, resetTripAFromDashboard, dtcStatusJson, startDtcScanFromDashboard, savedDtcJson,
        obdStatusJson, startObdScan, cancelDiagnosticScan, diagnosticTraceCsv))
    {
        Serial.printf("[WEB] SSID %s\n", ProjectConfig::kApSsid);
        Serial.println("[WEB] Open http://192.168.8.1/");
    }
    else
    {
        Serial.println(ProjectConfig::kEnablePhoneDashboard ? "[WEB] Dashboard startup failed" : "[WEB] Phone dashboard paused");
    }
    Serial.printf("[DISPLAY] ESP-NOW channel 1: %s\n", EspNowTelemetry::begin(ProjectConfig::kEnablePhoneDashboard) ? "started" : "FAILED");
    CenturyMonitor::begin();
}

void loopGreatScan()
{
    pollCanFrames();

    const uint32_t nowMs = millis();
    expireRequests(nowMs);
    tickObdDiagnostics(nowMs);
    tickBdycmWake(nowMs);
    tickCan2Discovery(nowMs);
    if (vehicleMode==VehicleProfile::Ranger) tickDtcScan(nowMs);
    scheduleBus(CanBus::Can1, nowMs);
    scheduleBus(CanBus::Can2, nowMs);
    if (vehicleMode==VehicleProfile::Ranger) tickTripComputer(nowMs);
    if (dtcSavePending) saveDtcBaseline();
    if (ProjectConfig::kEnablePhoneDashboard) dashboard.tick();
    EspNowTelemetry::tickControl(handleDisplayControl);
    sendDisplayTelemetry(nowMs);
    tickDiagnosticConsole();

    delay(2);
}
