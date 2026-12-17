#include "../shared/display_control.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace VehicleProfile;
int main() {
 const uint8_t fordRead[8]={3,0x19,2,0x8F},wake[8]={3,0x22,0xC1,4},session[8]={2,0x10,1},tester[8]={2,0x3E,0};
 for(const auto* bytes:{fordRead,wake,session,tester}) {
  assert(allowsFrame(Ranger,false,0,0x7E0,bytes,8));
  assert(!allowsFrame(GenericObd,false,0,0x7E0,bytes,8));
  assert(!allowsFrame(GenericObd,true,0,0x7E0,bytes,8));
  assert(!allowsFrame(GenericObd,true,1,0x7E0,bytes,8));
 }
 uint8_t bytes[8]={1,3};
 for(unsigned service=0;service<256;++service) {
  bytes[1]=service;
  assert(allowsFrame(GenericObd,true,0,0x7DF,bytes,8)==(service==3 || service==7 || service==10));
  assert(!allowsFrame(GenericObd,false,0,0x7DF,bytes,8));
 }
 bytes[1]=3;bytes[7]=1;assert(!allowsFrame(GenericObd,true,0,0x7DF,bytes,8));bytes[7]=0;
 assert(!allowsFrame(GenericObd,true,0,0x7DF,bytes,7));
 bytes[0]=0x30;bytes[1]=0;bytes[2]=5;
 for(unsigned id=0;id<=0x7FF;++id) assert(allowsFrame(GenericObd,true,0,id,bytes,8)==(id>=0x7E0 && id<=0x7E7));
 bytes[0]=0x32;bytes[2]=0;assert(allowsFrame(GenericObd,true,0,0x7E7,bytes,8));
 assert(!allowsFrame(Mode(255),true,0,0x7E7,bytes,8));
 using namespace DisplayControl;
 Request request;request.action=SetVehicleMode;request.id=1;
 Request decoded;
 for(uint8_t mode=0;mode<2;++mode) {request.module=mode;seal(request);assert(decode(&request,sizeof(request),decoded));}
 request.module=2;seal(request);assert(!decode(&request,sizeof(request),decoded));
 request.module=0;request.saved=1;seal(request);assert(!decode(&request,sizeof(request),decoded));
 request.saved=0;request.targetBoot=10;seal(request);RequestGate gate;uint8_t mac[6]={1,2,3,4,5,6};
 assert(gate.inspect(mac,request,10)==RequestGate::New);gate.commit(mac,request);
 assert(gate.inspect(mac,request,10)==RequestGate::Duplicate);
 request.module=1;seal(request);assert(gate.inspect(mac,request,10)==RequestGate::Reject);
 ObdDtc::Reader reader;assert(reader.start(100));reader.cancel(101);reader.clear();
 assert(!reader.active() && !reader.cancelled() && !reader.hasScan());
 for(unsigned ecu=0;ecu<ObdDtc::EcuCount;++ecu) for(unsigned mode=0;mode<3;++mode) {
  assert(reader.report(ecu,mode).state==ObdDtc::State::NotScanned && reader.report(ecu,mode).rawLength==0);
 }
 assert(reader.start(200));
 Telemetry::Packet packet;packet.flags=Telemetry::GenericObdMode;
 assert(Telemetry::validPayload(packet));
 for(unsigned field=0;field<Telemetry::Count;++field) assert(!Telemetry::has(packet,Telemetry::Field(field)));
 puts("Vehicle-mode tests passed: Generic read/FC allowlist, idle/CAN2/Ford blocking, mode wire validation, retry deduplication and stale-result clearing.");
}
