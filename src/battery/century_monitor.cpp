#include "century_monitor.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <project_config.h>

#include "../core/century_protocol.h"

namespace CenturyMonitor
{
namespace
{
portMUX_TYPE mutex = portMUX_INITIALIZER_UNLOCKED;
Snapshot data;
Century::StreamDecoder decoder;
uint32_t lastChunkMs = 0;
TaskHandle_t task = nullptr;

void setState(const State state, const bool connected)
{
    portENTER_CRITICAL(&mutex);
    data.state = state;
    data.connected = connected;
    if (!connected)
    {
        data.voltageValid = false;
        data.temperatureValid = false;
        data.socValid = false;
        decoder.reset();
    }
    portEXIT_CRITICAL(&mutex);
}

class ClientCallbacks final : public NimBLEClientCallbacks
{
    void onDisconnect(NimBLEClient*) override { setState(State::Retrying, false); }
} callbacks;

void liveNotification(NimBLERemoteCharacteristic*, uint8_t* bytes, size_t size, bool)
{
    const uint32_t now = millis();
    portENTER_CRITICAL(&mutex);
    if (data.connected)
    {
        if (static_cast<uint32_t>(now - lastChunkMs) > 2000) decoder.reset();
        lastChunkMs = now;
        Century::LiveReading reading;
        const size_t count = decoder.feed(bytes, size, reading);
        if (count)
        {
            data.voltage = reading.voltage;
            data.currentA = reading.currentA;
            data.temperatureC = reading.temperatureC;
            data.temperatureValid = reading.temperatureValid;
            data.soc = reading.soc;
            data.socValid = reading.socValid;
            data.voltageMs = now;
            data.voltageValid = true;
            data.frames += count;
        }
    }
    portEXIT_CRITICAL(&mutex);
}

void worker(void*)
{
    NimBLEDevice::init("GreatScan Century monitor");
    NimBLEDevice::setMTU(158); // Matches the captured battery's negotiated MTU.
    auto* client = NimBLEDevice::createClient();
    if (!client)
    {
        setState(State::Error, false);
        vTaskDelete(nullptr);
        return;
    }
    client->setClientCallbacks(&callbacks, false);
    client->setConnectTimeout(5);
    client->setConnectionParams(24, 40, 0, 400);
    const NimBLEAddress address(std::string(ProjectConfig::kCenturyBatteryAddress),
                                ProjectConfig::kCenturyBatteryAddressType);
    for (;;)
    {
        setState(State::Connecting, false);
        Serial.println("[CENTURY] Connecting to configured battery");
        if (client->connect(address))
        {
            setState(State::Discovering, client->isConnected());
            // Match Android's captured full service/characteristic discovery.
            // Some battery GATT servers do not implement discovery by UUID.
            const auto* services = client->getServices(true);
            NimBLERemoteService* service = nullptr;
            for (auto* candidate : *services)
                if (candidate->getUUID() == NimBLEUUID(uint16_t(0xffe0))) service = candidate;
            Serial.printf("[CENTURY] Services=%u FFE0=%s error=%d MTU=%u\n",
                static_cast<unsigned>(services->size()), service ? "found" : "missing",
                client->getLastError(), client->getMTU());
            NimBLERemoteCharacteristic* live = nullptr;
            if (service)
            {
                for (auto* candidate : *service->getCharacteristics(true))
                    if (candidate->getUUID() == NimBLEUUID(uint16_t(0xffe1))) live = candidate;
            }
            Serial.printf("[CENTURY] FFE1=%s notify=%d writeNoResponse=%d error=%d\n",
                live ? "found" : "missing", live && live->canNotify(),
                live && live->canWriteNoResponse(), client->getLastError());
            if (live && live->canNotify() && live->canWriteNoResponse() &&
                live->subscribe(true, liveNotification, true))
            {
                setState(State::Connected, client->isConnected());
                Serial.println("[CENTURY] Subscribed; polling voltage/current/temperature/charge level");
                const uint32_t connectedMs = millis();
                uint32_t lastLogMs = connectedMs - 10000;
                while (client->isConnected())
                {
                    // Only the observed read-data request; no clock/configuration/OTA writes.
                    if (!live->writeValue(Century::kLiveRequest, sizeof(Century::kLiveRequest), false)) break;
                    const auto current = snapshot();
                    if (current.voltageValid && static_cast<uint32_t>(millis() - lastLogMs) >= 10000)
                    {
                        lastLogMs = millis();
                        Serial.printf("[CENTURY] frames=%lu V=%.3f A=%.3f temp=%u valid=%d SOC=%u valid=%d\n",
                            static_cast<unsigned long>(current.frames), current.voltage, current.currentA,
                            current.temperatureC, current.temperatureValid, current.soc, current.socValid);
                    }
                    const uint32_t lastReply = current.voltageValid ? current.voltageMs : connectedMs;
                    if (static_cast<uint32_t>(millis() - lastReply) >= 15000) break;
                    vTaskDelay(pdMS_TO_TICKS(ProjectConfig::kCenturyPollMs));
                }
            }
            else Serial.printf("[CENTURY] Live-data setup failed; error=%d\n", client->getLastError());
            if (client->isConnected()) client->disconnect();
        }
        setState(State::Retrying, false);
        // Wait for disconnection before reusing the client and its GATT cache.
        while (client->isConnected()) vTaskDelay(pdMS_TO_TICKS(100));
        vTaskDelay(pdMS_TO_TICKS(ProjectConfig::kCenturyReconnectMs));
    }
}
}

void begin()
{
    if (!ProjectConfig::kEnableCenturyMonitor || task || !ProjectConfig::kCenturyBatteryAddress[0]) return;
    setState(State::Connecting, false);
    if (xTaskCreate(worker, "century-ble", 6144, nullptr, 1, &task) != pdPASS)
    {
        task = nullptr;
        setState(State::Error, false);
        Serial.println("[CENTURY] Could not allocate BLE worker");
    }
}

Snapshot snapshot()
{
    portENTER_CRITICAL(&mutex);
    const Snapshot copy = data;
    portEXIT_CRITICAL(&mutex);
    return copy;
}

const char* statusText(const Snapshot& value, const uint32_t nowMs)
{
    switch (value.state)
    {
    case State::Disabled: return "Disabled";
    case State::Connecting: return "Connecting";
    case State::Discovering: return "Discovering";
    case State::Retrying: return "Disconnected - retrying";
    case State::Error: return "Monitor unavailable";
    case State::Connected:
        return value.connected && Century::fresh(value.voltageValid, value.voltageMs, nowMs, ProjectConfig::kCenturyStaleMs)
                   ? "Live" : "Waiting for battery data";
    }
    return "Unavailable";
}
}
