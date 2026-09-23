#include "espnow_telemetry.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_system.h>

namespace EspNowTelemetry {
namespace {
const uint8_t broadcast[6] = {255,255,255,255,255,255};
bool ready = false;
uint32_t boot = 0, sequence = 0, failures = 0;
portMUX_TYPE controlLock = portMUX_INITIALIZER_UNLOCKED;
DisplayControl::Request pending;
uint8_t pendingMac[6]{};
bool hasPending = false;
DisplayControl::RequestGate gate;
DisplayControl::Response cached;
uint32_t responseSequence = 0;
wifi_interface_t peerInterface = WIFI_IF_STA;
void receive(const uint8_t* mac, const uint8_t* bytes, int size) {
    DisplayControl::Request request;
    if (size < 0 || !DisplayControl::decode(bytes, size, request) || request.targetBoot != boot) return;
    portENTER_CRITICAL(&controlLock);
    if (!hasPending) { pending=request; memcpy(pendingMac,mac,6); hasPending=true; }
    portEXIT_CRITICAL(&controlLock);
}
}
bool begin(bool phoneDashboard) {
    if (!phoneDashboard) {
        WiFi.persistent(false);
        if (!WiFi.mode(WIFI_STA)) return false;
        WiFi.disconnect();
    }
    if (esp_wifi_set_channel(Telemetry::Channel, WIFI_SECOND_CHAN_NONE) != ESP_OK ||
        esp_now_init() != ESP_OK) return false;
    esp_now_peer_info_t peer{};
    memcpy(peer.peer_addr, broadcast, 6);
    peer.channel = Telemetry::Channel;
    peer.ifidx = phoneDashboard ? WIFI_IF_AP : WIFI_IF_STA;
    peerInterface = peer.ifidx;
    if (esp_now_add_peer(&peer) != ESP_OK) { esp_now_deinit(); return false; }
    boot = esp_random();
    if (esp_now_register_recv_cb(receive) != ESP_OK) { esp_now_deinit(); return false; }
    ready = true;
    return true;
}
void send(Telemetry::Packet packet) {
    if (!ready) return;
    packet.boot = boot; packet.sequence = ++sequence;
    for (uint8_t part=0; part<Telemetry::partsFor<Telemetry::Packet>(); ++part) {
    const auto frame = Telemetry::frameFor(packet,Telemetry::Gauges,part);
    if (esp_now_send(broadcast, reinterpret_cast<const uint8_t*>(&frame), sizeof(frame)) != ESP_OK) {
        if (++failures % 25 == 1) Serial.printf("[DISPLAY] ESP-NOW queue failures: %lu\n", static_cast<unsigned long>(failures));
    }
    }
}
void tickControl(ControlHandler handler) {
    if (!ready) return;
    DisplayControl::Request request; uint8_t mac[6]; bool available;
    portENTER_CRITICAL(&controlLock);
    available=hasPending;
    if (available) { request=pending; memcpy(mac,pendingMac,6); hasPending=false; }
    portEXIT_CRITICAL(&controlLock);
    if (!available) return;
    const auto decision=gate.inspect(mac,request,boot);
    if (decision==DisplayControl::RequestGate::Reject) return;
    if (!esp_now_is_peer_exist(mac)) {
        esp_now_peer_info_t peer{}; memcpy(peer.peer_addr,mac,6);
        peer.channel=Telemetry::Channel; peer.ifidx=peerInterface;
        if (esp_now_add_peer(&peer)!=ESP_OK) return;
    }
    if (decision==DisplayControl::RequestGate::New) {
        cached={}; cached.boot=boot; cached.clientBoot=request.clientBoot; cached.requestId=request.id;
        cached.action=request.action; cached.module=request.module; cached.saved=request.saved;
        handler(request,cached);
        gate.commit(mac,request);
    }
    // A retry gets the same action outcome but a new transport sequence.
    cached.sequence=++responseSequence;
    for (uint8_t part=0; part<Telemetry::partsFor<DisplayControl::Response>(); ++part) {
        const auto frame=Telemetry::frameFor(cached,Telemetry::Diagnostics,part);
        esp_now_send(mac,reinterpret_cast<const uint8_t*>(&frame),sizeof(frame));
    }
}
}
