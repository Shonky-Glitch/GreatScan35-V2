#pragma once

#include <Arduino.h>
#include <WebServer.h>

class WebDashboard
{
public:
    using StatusProvider = String (*)();

    bool begin(StatusProvider statusProvider);
    void tick();

private:
    WebServer server_{80};
    StatusProvider statusProvider_ = nullptr;
};

