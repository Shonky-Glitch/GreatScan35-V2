#include "display_link.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_system.h>
namespace DisplayLink {
namespace {
Telemetry::Receiver gauges;
DisplayControl::Receiver replies;
portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
bool radio=false,waiting=false,hasResult=false;
uint32_t clientBoot=0,nextId=0,sentMs=0,startedMs=0;
DisplayControl::Request pending;
DisplayControl::Response completed;
String status;
String cachedVin="Not read / tap READ VIN";
uint32_t vinBoot=0,nextVinQuery=0;

void receive(const esp_now_recv_info_t* info,const uint8_t* bytes,int size) {
    if(!info) return;
    const uint8_t* mac=info->src_addr;
    Telemetry::Frame frame;
    if(size<0 || !Telemetry::decode(bytes,size,frame)) return;
    portENTER_CRITICAL(&lock);
    if(frame.kind==Telemetry::Gauges) gauges.accept(mac,&frame,sizeof(frame),millis());
    else if(!memcmp(mac,gauges.mac(),6)) replies.accept(mac,&frame,sizeof(frame),millis());
    portEXIT_CRITICAL(&lock);
}
bool sendPending() {
    uint8_t mac[6];
    portENTER_CRITICAL(&lock); memcpy(mac,gauges.mac(),6); portEXIT_CRITICAL(&lock);
    if(!esp_now_is_peer_exist(mac)) {
        esp_now_peer_info_t peer{}; memcpy(peer.peer_addr,mac,6); peer.channel=Telemetry::Channel; peer.ifidx=WIFI_IF_STA;
        if(esp_now_add_peer(&peer)!=ESP_OK) return false;
    }
    sentMs=millis();
    return esp_now_send(mac,reinterpret_cast<const uint8_t*>(&pending),sizeof(pending))==ESP_OK;
}
}
void begin() {
    WiFi.persistent(false); WiFi.mode(WIFI_STA); WiFi.disconnect();
    radio=esp_wifi_set_channel(Telemetry::Channel,WIFI_SECOND_CHAN_NONE)==ESP_OK && esp_now_init()==ESP_OK;
    if(radio) radio=esp_now_register_recv_cb(receive)==ESP_OK;
    clientBoot=esp_random();
}
bool ready() { return radio; }
bool snapshot(Telemetry::Packet& packet) {
    portENTER_CRITICAL(&lock); packet=gauges.packet(); const bool live=gauges.fresh(millis()); portEXIT_CRITICAL(&lock);
    return live;
}
bool busy() { return waiting; }
String message() { return status; }
String vinText() {
    Telemetry::Packet p;if(!snapshot(p)) return "Waiting for Autosport...";
    return p.boot==vinBoot?cachedVin:String("Not read / tap READ VIN");
}
bool enqueue(DisplayControl::Action action,uint8_t module,uint8_t saved) {
    if(waiting && pending.action!=DisplayControl::Query && pending.action!=DisplayControl::QueryObd && pending.action!=DisplayControl::QueryVin && pending.action!=DisplayControl::QueryFuel) return false;
    Telemetry::Packet p; if(!snapshot(p)) { status="Display link unavailable"; return false; }
    pending={}; pending.targetBoot=p.boot; pending.clientBoot=clientBoot; pending.id=++nextId;
    if(!pending.id) pending.id=++nextId;
    pending.action=action; pending.module=module; pending.saved=saved;
    DisplayControl::seal(pending); waiting=true; hasResult=false; startedMs=millis();
    status="Waiting for Autosport...";
    if(action==DisplayControl::StartVin) {vinBoot=p.boot;cachedVin="Reading VIN...";nextVinQuery=0;}
    sendPending(); return true;
}
bool request(DisplayControl::Action action,uint8_t module,bool saved) {return enqueue(action,module,saved);}
bool fuelCommand(DisplayControl::Action action,uint16_t tenthsLitres) {
    const uint8_t low=tenthsLitres&255,high=tenthsLitres>>8;
    return DisplayControl::fuelAction(action) && DisplayControl::validSelection(action,low,high) && enqueue(action,low,high);
}
void tick() {
    Telemetry::Packet current;const bool currentLive=snapshot(current);
    if(currentLive && current.boot!=vinBoot) {vinBoot=current.boot;cachedVin="Not read / tap READ VIN";nextVinQuery=0;}
    if(!waiting) {
        if(currentLive && !hasResult && int32_t(millis()-nextVinQuery)>=0 && request(DisplayControl::QueryVin)) nextVinQuery=millis()+2000;
        return;
    }
    DisplayControl::Response response; bool fresh;
    portENTER_CRITICAL(&lock); response=replies.packet(); fresh=replies.fresh(millis()); portEXIT_CRITICAL(&lock);
    if(fresh && response.boot==pending.targetBoot && response.clientBoot==clientBoot && response.requestId==pending.id) {
        if(response.action==DisplayControl::QueryVin) {
            char vin[18]={};if(response.available) memcpy(vin,response.raw,17);
            cachedVin=response.available?String(vin):String(response.message);
            vinBoot=response.boot;
        } else if(response.action==DisplayControl::StartVin) {
            if(!response.accepted) cachedVin=response.message;
            nextVinQuery=0;
        } else if(response.action==DisplayControl::SetVehicleMode && response.accepted) {
            cachedVin="Not read / tap READ VIN";nextVinQuery=0;
        }
        completed=response; hasResult=true; waiting=false; status=response.message; return;
    }
    Telemetry::Packet p; const bool live=snapshot(p);
    if((live && p.boot!=pending.targetBoot) || uint32_t(millis()-startedMs)>4500) {
        status=(pending.action==DisplayControl::Query || pending.action==DisplayControl::QueryObd || pending.action==DisplayControl::QueryVin || pending.action==DisplayControl::QueryFuel) ? "No reply - reconnecting" : "No acknowledgement; check result before retry";
        waiting=false; return;
    }
    if(uint32_t(millis()-sentMs)>=350) sendPending();
}
bool result(DisplayControl::Response& response) {
    if(!hasResult) return false;
    response=completed; hasResult=false; return true;
}
}
