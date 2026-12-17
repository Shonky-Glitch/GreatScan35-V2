#include "display_link.h"
#include <esp_now.h>
#include <cassert>
#include <cstdio>
#include <cstring>
uint32_t testNow=100;
Receive receiver=nullptr;
DisplayControl::Request sent;
int sentCount=0;
int esp_now_send(const uint8_t*,const uint8_t* data,size_t length) {
 assert(DisplayControl::decode(data,length,sent));++sentCount;return ESP_OK;
}
const uint8_t mac[6]={1,2,3,4,5,6};
Telemetry::Packet packet;
uint32_t responseSequence=0;
template<class T> void deliver(T& data,Telemetry::Kind kind) {
 esp_now_recv_info_t info{mac};
 for(uint8_t i=0;i<Telemetry::partsFor<T>();++i) {
  auto frame=Telemetry::frameFor(data,kind,i);receiver(&info,reinterpret_cast<const uint8_t*>(&frame),sizeof(frame));
 }
}
void gauges(uint32_t boot) {packet.boot=boot;++packet.sequence;deliver(packet,Telemetry::Gauges);}
void answer(bool available,uint8_t state,const char* message="") {
 DisplayControl::Response r;r.boot=sent.targetBoot;r.clientBoot=sent.clientBoot;r.requestId=sent.id;r.sequence=++responseSequence;r.action=sent.action;r.accepted=1;
 if(r.action==DisplayControl::QueryVin) {
  r.available=available;r.modules[0].state=state;
  if(available){r.rawLength=17;memcpy(r.raw,"MPBUMFF50GX123456",17);memset(r.raw+17,'X',sizeof(r.raw)-17);} // no implicit NUL allowed
 }
 snprintf(r.message,sizeof(r.message),"%s",message);deliver(r,Telemetry::Diagnostics);DisplayLink::tick();
}
void consume() {DisplayControl::Response r;assert(DisplayLink::result(r));}
int main() {
 DisplayLink::begin();gauges(123);DisplayLink::tick();assert(sent.action==DisplayControl::QueryVin);
 answer(true,uint8_t(ObdVin::State::Available));assert(DisplayLink::vinText()=="MPBUMFF50GX123456");consume();
 assert(DisplayLink::request(DisplayControl::StartVin));assert(DisplayLink::vinText()=="Reading VIN...");
 answer(false,0,"VIN read started");consume();DisplayLink::tick();assert(sent.action==DisplayControl::QueryVin);
 answer(false,uint8_t(ObdVin::State::NoResponse),"No VIN response / ignition ON");consume();assert(DisplayLink::vinText()=="No VIN response / ignition ON");
 assert(DisplayLink::request(DisplayControl::QueryVin));answer(true,uint8_t(ObdVin::State::Available));consume();
 testNow+=2100;assert(DisplayLink::vinText()=="Waiting for Autosport...");
 gauges(124);DisplayLink::tick();assert(DisplayLink::vinText()=="Not read / tap READ VIN");
 // New boot does not accept a previously cached VIN.
 assert(sent.targetBoot==124);answer(false,uint8_t(ObdVin::State::NotRead),"Not read / tap READ VIN");consume();
 assert(DisplayLink::request(DisplayControl::QueryVin));answer(true,uint8_t(ObdVin::State::Available));consume();
 assert(DisplayLink::request(DisplayControl::SetVehicleMode,VehicleProfile::GenericObd));answer(false,0,"Generic OBD mode saved");consume();assert(DisplayLink::vinText()=="Not read / tap READ VIN");
 assert(DisplayLink::request(DisplayControl::QueryVin));assert(DisplayLink::request(DisplayControl::StartVin));
 assert(!DisplayLink::request(DisplayControl::StartObdScan)); // commands remain stop-and-wait
 answer(false,0,"VIN read started");consume();
 assert(DisplayLink::fuelCommand(DisplayControl::ApplyFuel,2000));
 assert(sent.action==DisplayControl::ApplyFuel && sent.module==208 && sent.saved==7);
 assert(!DisplayLink::request(DisplayControl::ResetTrip));
 DisplayControl::Response fuelReply;fuelReply.boot=sent.targetBoot;fuelReply.clientBoot=sent.clientBoot;fuelReply.requestId=sent.id;
 fuelReply.sequence=++responseSequence;fuelReply.action=sent.action;fuelReply.module=sent.module;fuelReply.saved=sent.saved;fuelReply.accepted=1;
 FuelCalibration::State fuel;fuel.factor=1.1f;DisplayControl::fuelSnapshot(fuel,fuelReply);deliver(fuelReply,Telemetry::Diagnostics);DisplayLink::tick();
 DisplayControl::Response received;assert(DisplayLink::result(received));FuelCalibration::State state;
 assert(DisplayControl::fuelState(received,state) && state.factor==1.1f && !DisplayLink::busy());
 assert(!DisplayLink::fuelCommand(DisplayControl::ApplyFuel,49));
 assert(!DisplayLink::fuelCommand(DisplayControl::StartScan));
 puts("5B VIN link tests passed: polling, fixed-length VIN, fresh reads, errors, link loss, reboot, profile clearing and command serialization.");
}
