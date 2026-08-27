#include "greatscan_runtime.h"

#include <Arduino.h>
#include <SPI.h>
#include <driver/twai.h>
#include <mcp2515.h>

#include <project_config.h>

#include "../core/decoders.h"
#include "../core/functional_discovery.h"
#include "../core/isotp.h"
#include "../core/protocol_types.h"
#include "../network/web_dashboard.h"

namespace
{
enum class RequestKind : uint8_t
{
    None,
    Session,
    TesterPresent,
    Mode01,
    ReadDid,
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
    uint32_t lastRequestMs = 0;

    PollItem(
        const RequestKind requestKind,
        const ModuleRoute& moduleRoute,
        const uint16_t requestCode,
        const uint32_t requestPeriodMs,
        const int8_t sessionIndex)
        : kind(requestKind),
          route(moduleRoute),
          code(requestCode),
          periodMs(requestPeriodMs),
          requiredSession(sessionIndex)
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
    {RequestKind::Mode01, FordRoutes::Pcm, 0x0D, 250, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x0B, 300, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x05, 1500, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x04, 1200, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x0F, 2000, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x10, 1500, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x2F, 3000, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x33, 5000, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x42, 1200, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x49, 1200, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x59, 1200, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x5C, 2500, -1},
    {RequestKind::Mode01, FordRoutes::Pcm, 0x5E, 1200, -1},

    {RequestKind::ReadDid, FordRoutes::Pcm, 0x051C, 1500, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0x03DC, 1200, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0x03F6, 1200, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0x03F5, 1200, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0x0522, 2500, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0x0579, 2000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, 0xDD05, 3000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, FordTestDids::PcmSupplyVoltage, 3000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, FordTestDids::PcmRaw[0], 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, FordTestDids::PcmRaw[1], 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, FordTestDids::PcmRaw[2], 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, FordTestDids::PcmRaw[3], 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, FordTestDids::PcmRaw[4], 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, FordTestDids::PcmRaw[5], 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, FordTestDids::PcmRaw[6], 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Pcm, FordTestDids::PcmRaw[7], 5000, -1},
    {RequestKind::ReadDid, FordRoutes::Tcm, 0x1E1C, 800, -1},

    {RequestKind::ReadDid, FordRoutes::Gwm, 0x0202, 5000, static_cast<int8_t>(kGwmSessionIndex)},
    {RequestKind::ReadDid, FordRoutes::Ipc, 0x0202, 5000, static_cast<int8_t>(kIpcSessionIndex)},
    {RequestKind::ReadDid, FordRoutes::Ipc, 0x404C, 5000, static_cast<int8_t>(kIpcSessionIndex)},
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
WebDashboard dashboard;
uint32_t can2ReceivedFrameCount = 0;
uint32_t lastCan2CountLogMs = 0;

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

bool sendRaw(const CanBus bus, const uint32_t canId, const uint8_t* data, const size_t length)
{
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
    return sent;
}

void tickBdycmWake(const uint32_t nowMs)
{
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

void sendFlowControl(const PendingRequest& request)
{
    const uint8_t flowControl[8] = {0x30, 0x00, 0x00, 0, 0, 0, 0, 0};
    sendRaw(request.route.bus, request.route.requestId, flowControl, sizeof(flowControl));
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
    if (!buses[1].started)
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
        if (nrc == 0x78)
        {
            if (static_cast<uint32_t>(nowMs - request.startedMs) >= ProjectConfig::kResponsePendingMaxMs)
            {
                Serial.printf("[UDS] %s response-pending limit reached for service 0x%02X\n",
                              request.route.name,
                              rejectedService);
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
            if (request.route.responseId == 0x7E9 && did == 0x1E1C && length >= 5)
            {
                const uint16_t raw = static_cast<uint16_t>((static_cast<uint16_t>(payload[3]) << 8) | payload[4]);
                Serial.printf("[TCM] DID 1E1C raw %u\n", raw);
            }
            decodeFordDid(request.route.responseId, did, &payload[3], length - 3, nowMs, liveData);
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
    BusState& busState = buses[busIndex(bus)];
    busState.lastRxMs = nowMs;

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
    const IsoTpReassembler::Result result = assembler.ingest(canId, data, length, nowMs);
    if (result == IsoTpReassembler::Result::Started)
    {
        request.sentMs = nowMs;
        sendFlowControl(request);
    }
    else if (result == IsoTpReassembler::Result::Continued)
    {
        request.sentMs = nowMs;
    }
    else if (result == IsoTpReassembler::Result::Complete)
    {
        handleCompletedPayload(bus, assembler.payload(), assembler.payloadLength(), nowMs);
    }
    else if (result == IsoTpReassembler::Result::Error)
    {
        Serial.printf("[ISOTP] Reassembly error from %s\n", request.route.name);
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
            if ((frame.can_id & CAN_EFF_FLAG) == 0)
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
        isoTp[index].expire(nowMs, ProjectConfig::kIsoTpTimeoutMs);
        PendingRequest& request = pending[index];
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

    if (scheduleSessionWork(bus, nowMs))
    {
        return;
    }

    PollItem* best = nullptr;
    uint32_t bestScore = 0;
    for (PollItem& item : pollItems)
    {
        if (item.route.bus != bus)
        {
            continue;
        }
        if (bus == CanBus::Can2 && !can2RouteDiscovered(item.route))
        {
            continue;
        }
        if (item.requiredSession >= 0 && !sessions[item.requiredSession].active)
        {
            continue;
        }

        const uint32_t elapsed = item.lastRequestMs == 0 ? item.periodMs : static_cast<uint32_t>(nowMs - item.lastRequestMs);
        if (elapsed < item.periodMs)
        {
            continue;
        }
        const uint32_t score = (elapsed / item.periodMs) * 1000U + (elapsed % item.periodMs) * 1000U / item.periodMs;
        if (!best || score > bestScore)
        {
            best = &item;
            bestScore = score;
        }
    }

    if (best)
    {
        sendPollItem(*best, nowMs);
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

    String json;
    json.reserve(1400);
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
    json += ","; appendMetricJson(json, "rpm", liveData.rpm, nowMs, ProjectConfig::kLiveMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "speed", liveData.speedKph, nowMs, ProjectConfig::kLiveMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "boost", liveData.boostKpa, nowMs, ProjectConfig::kLiveMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "map", liveData.mapKpa, nowMs, ProjectConfig::kLiveMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "coolant", liveData.coolantC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "load", liveData.engineLoadPct, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "maf", liveData.mafGps, nowMs, ProjectConfig::kSlowMetricStaleMs, 2);
    json += ","; appendMetricJson(json, "act", liveData.airChargeTempC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "atfRaw", liveData.atfRaw, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "fuelRate", liveData.fuelRateLph, nowMs, ProjectConfig::kSlowMetricStaleMs, 2);
    json += ","; appendMetricJson(json, "rail", liveData.fuelRailPressureMpa, nowMs, ProjectConfig::kSlowMetricStaleMs, 2);
    json += ","; appendMetricJson(json, "desiredRail", liveData.desiredFuelPressureMpa, nowMs, ProjectConfig::kSlowMetricStaleMs, 2);
    json += ","; appendMetricJson(json, "dpf", liveData.dpfPct, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "egt12", liveData.egt12C, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "egt13", liveData.egt13C, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "moduleVoltage", liveData.moduleVoltageV, nowMs, ProjectConfig::kSlowMetricStaleMs, 2);
    json += ","; appendMetricJson(json, "intakeAir", liveData.intakeAirC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "fuelLevel", liveData.fuelLevelPct, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "throttle", liveData.throttlePct, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "oilTemp", liveData.oilTempC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "fuelTemp", liveData.fuelTempC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "ambient", liveData.ambientC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "pcmSupplyVoltage", liveData.pcmSupplyVoltageV, nowMs, ProjectConfig::kSlowMetricStaleMs, 3);
    json += ","; appendMetricJson(json, "pcmF433", liveData.pcmTestRaw[0], nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "pcmF43C", liveData.pcmTestRaw[1], nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "pcm033C", liveData.pcmTestRaw[2], nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "pcm035A", liveData.pcmTestRaw[3], nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "pcm03BA", liveData.pcmTestRaw[4], nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "pcm0914", liveData.pcmTestRaw[5], nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "pcm0915", liveData.pcmTestRaw[6], nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "pcm9800", liveData.pcmTestRaw[7], nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "batterySoc", liveData.batterySocPct, nowMs, ProjectConfig::kSlowMetricStaleMs, 0);
    json += ","; appendMetricJson(json, "batteryVoltage", liveData.batteryVoltageV, nowMs, ProjectConfig::kSlowMetricStaleMs, 2);
    json += ","; appendMetricJson(json, "batteryCurrent", liveData.batteryCurrentA, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "batteryTemp", liveData.batteryTempC, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += ","; appendMetricJson(json, "odometer", liveData.odometerKm, nowMs, ProjectConfig::kSlowMetricStaleMs, 1);
    json += "}";
    return json;
}
}

void setupGreatScan()
{
    Serial.begin(115200);
    delay(500);
    Serial.println();
    Serial.println("[BOOT] GreatScan 3.5 V2");
    Serial.println("[BOOT] Fixed routing: PCM/TCM=CAN1, confirmed 11-module map=CAN2");
    Serial.println("[BOOT] CAN2 discovery: proven functional 7DF C104 -> 0202 gateway handshake");
    Serial.println("[BOOT] Physical GWM/IPC sessions start only after functional discovery");
    Serial.println("[BOOT] BdyCM 726->72E remains on CAN1 after proven C104 wake/session 01");
    Serial.println("[BOOT] Read-only live data; DTC clearing is not present");

    Serial.printf("[CAN1] %s at 500 kbit/s\n", startCan1() ? "started" : "FAILED");
    Serial.printf("[CAN2] %s at 500 kbit/s\n", startCan2() ? "started" : "FAILED");
    beginCan2Discovery(millis());

    if (dashboard.begin(statusJson))
    {
        Serial.printf("[WEB] SSID %s\n", ProjectConfig::kApSsid);
        Serial.println("[WEB] Open http://192.168.8.1/");
    }
    else
    {
        Serial.println("[WEB] Dashboard startup failed");
    }
}

void loopGreatScan()
{
    dashboard.tick();
    pollCanFrames();

    const uint32_t nowMs = millis();
    expireRequests(nowMs);
    tickBdycmWake(nowMs);
    tickCan2Discovery(nowMs);
    scheduleBus(CanBus::Can1, nowMs);
    scheduleBus(CanBus::Can2, nowMs);

    delay(2);
}
