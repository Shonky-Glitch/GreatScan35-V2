#pragma once

#include <Arduino.h>
#include <WebServer.h>

class WebDashboard
{
public:
    using StatusProvider = String (*)();
    using ActionHandler = bool (*)();

    bool begin(
        StatusProvider statusProvider,
        ActionHandler resetTripAHandler,
        StatusProvider dtcStatusProvider,
        ActionHandler startDtcScanHandler,
        StatusProvider savedDtcProvider,
        StatusProvider obdStatusProvider,
        ActionHandler startObdHandler,
        ActionHandler cancelDiagnosticHandler,
        StatusProvider diagnosticTraceProvider);
    void tick();

private:
    WebServer server_{80};
    StatusProvider statusProvider_ = nullptr;
    ActionHandler resetTripAHandler_ = nullptr;
    StatusProvider dtcStatusProvider_ = nullptr;
    ActionHandler startDtcScanHandler_ = nullptr;
    StatusProvider savedDtcProvider_ = nullptr;
    StatusProvider obdStatusProvider_ = nullptr;
    ActionHandler startObdHandler_ = nullptr;
    ActionHandler cancelDiagnosticHandler_ = nullptr;
    StatusProvider diagnosticTraceProvider_ = nullptr;
};
