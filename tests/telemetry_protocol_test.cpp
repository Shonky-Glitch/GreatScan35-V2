#include "../shared/display_control.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace Telemetry;
uint8_t mac[]={1,2,3,4,5,6},other[]={6,5,4,3,2,1};
template<class T,Kind K> bool deliver(MessageReceiver<T,K>& r,const T& p,uint32_t now,const uint8_t* source=mac) {
 bool complete=false;
 for(uint8_t i=0;i<partsFor<T>();++i) {auto f=frameFor(p,K,i);complete=r.accept(source,&f,sizeof(f),now);}
 return complete;
}
int main() {
 assert(crc32("123456789",9)==0xcbf43926);
 Packet p;p.boot=42;p.sequence=1;set(p,Speed,103);set(p,AuxCurrent,-92.638f);set(p,TripPeakRail,160);
 set(p,Coolant,std::numeric_limits<float>::infinity());assert(!has(p,Coolant));
 Receiver r;assert(!r.fresh(0));assert(deliver(r,p,100));assert(r.fresh(2100)&&!r.fresh(2101));
 assert(r.packet().values[AuxCurrent]==-92.638f && has(r.packet(),TripPeakRail));
 assert(!deliver(r,p,2000));assert(!r.fresh(2101));
 ++p.sequence;assert(!deliver(r,p,2200,other));assert(deliver(r,p,2300));
 --p.sequence;assert(!deliver(r,p,2400));
 ++p.boot;p.sequence=0xfffffffe;assert(deliver(r,p,0xfffffff0));
 p.sequence=1;assert(deliver(r,p,0xfffffff5));assert(r.fresh(20)&&!r.fresh(3000));
 // A partial next snapshot does not overwrite values or refresh freshness.
 ++p.sequence;set(p,Speed,120);auto f=frameFor(p,Gauges,0);
 assert(!r.accept(mac,&f,sizeof(f),1000));assert(r.packet().values[Speed]==103);assert(!r.fresh(3000));
 // Complete in reverse fragment order, no mixing of different sequences.
 Receiver reverse;
 for(int i=partsFor<Packet>()-1;i>=0;--i){f=frameFor(p,Gauges,i);const bool complete=reverse.accept(mac,&f,sizeof(f),10);assert(complete==(i==0));}
 Receiver missing;f=frameFor(p,Gauges,0);assert(!missing.accept(mac,&f,sizeof(f),10));
 ++p.sequence;f=frameFor(p,Gauges,1);assert(!missing.accept(mac,&f,sizeof(f),20));
 assert(!missing.fresh(20));f=frameFor(p,Gauges,0);assert(!missing.accept(mac,&f,sizeof(f),25));
 f=frameFor(p,Gauges,2);assert(missing.accept(mac,&f,sizeof(f),26));
 Frame out;assert(decode(&f,sizeof(f),out));assert(!decode(&f,sizeof(f)-1,out));assert(!decode(nullptr,sizeof(f),out));
 auto bad=f;bad.bytes[1]^=1;assert(!decode(&bad,sizeof(bad),out));
 bad=f;++bad.version;seal(bad);assert(!decode(&bad,sizeof(bad),out));
 bad=f;bad.part=bad.parts;seal(bad);assert(!decode(&bad,sizeof(bad),out));
 bad=f;bad.totalBytes=0;seal(bad);assert(!decode(&bad,sizeof(bad),out));
 Packet invalid=p;invalid.values[Speed]=std::numeric_limits<float>::quiet_NaN();Receiver invalidReceiver;assert(!deliver(invalidReceiver,invalid,100));
 invalid=p;invalid.valid[1]|=uint64_t(1)<<63;assert(!deliver(invalidReceiver,invalid,100));
 // A timed-out fragment collection must restart without exposing half a value set.
 Receiver expired;f=frameFor(p,Gauges,0);assert(!expired.accept(mac,&f,sizeof(f),1));
 f=frameFor(p,Gauges,1);assert(!expired.accept(mac,&f,sizeof(f),3000));assert(!expired.fresh(3000));
 using namespace DisplayControl;
 Request request;request.targetBoot=42;request.clientBoot=7;request.id=1;request.action=ResetTrip;DisplayControl::seal(request);
 Request decoded;assert(DisplayControl::decode(&request,sizeof(request),decoded));
 RequestGate gate;assert(gate.inspect(mac,request,42)==RequestGate::New);gate.commit(mac,request);
 assert(gate.inspect(mac,request,42)==RequestGate::Duplicate); // retry cannot reset twice
 assert(gate.inspect(other,request,42)==RequestGate::Reject);
 assert(gate.inspect(mac,request,43)==RequestGate::Reject); // sender reboot invalidates action
 auto changed=request;changed.action=StartScan;DisplayControl::seal(changed);assert(gate.inspect(mac,changed,42)==RequestGate::Reject);
 ++request.id;DisplayControl::seal(request);assert(gate.inspect(mac,request,42)==RequestGate::New);gate.commit(mac,request);
 --request.id;DisplayControl::seal(request);assert(gate.inspect(mac,request,42)==RequestGate::Reject);
 request.action=99;DisplayControl::seal(request);assert(!DisplayControl::decode(&request,sizeof(request),decoded));
 Response response;response.boot=42;response.sequence=1;response.rawLength=256;response.raw[255]=0x8f;response.available=1;
 DisplayControl::Receiver replies;assert(deliver(replies,response,10));assert(replies.packet().raw[255]==0x8f);
 ++response.sequence;response.rawLength=257;assert(!deliver(replies,response,20));
 // New OBD actions preserve the packed request/response sizes and old Ford IDs.
 request.action=QueryObd;request.saved=0;
 for(unsigned selection=0;selection<24;++selection) {
  request.module=selection;DisplayControl::seal(request);assert(DisplayControl::decode(&request,sizeof(request),decoded));
 }
 request.module=24;DisplayControl::seal(request);assert(!DisplayControl::decode(&request,sizeof(request),decoded));
 request.module=0;request.saved=1;DisplayControl::seal(request);assert(!DisplayControl::decode(&request,sizeof(request),decoded));
 request.saved=0;request.action=StartObdScan;DisplayControl::seal(request);assert(DisplayControl::decode(&request,sizeof(request),decoded));
 request.action=CancelScan;DisplayControl::seal(request);assert(DisplayControl::decode(&request,sizeof(request),decoded));
 request.module=1;DisplayControl::seal(request);assert(!DisplayControl::decode(&request,sizeof(request),decoded));
 response={};response.action=QueryObd;response.module=23;response.phase=3;response.completed=3;
 response.modules[7].state=uint8_t(ObdDtc::State::Cancelled);response.modules[7].count=127;response.rawLength=256;
 assert(validPayload(response));response.modules[7].count=128;assert(!validPayload(response));
 response.modules[7].count=0;response.modules[7].error=1;assert(!validPayload(response));
 response.modules[7].error=0;response.module=24;assert(!validPayload(response));
 request={};request.targetBoot=42;request.clientBoot=7;request.id=3;
 request.action=ApplyFuel;request.module=2000&255;request.saved=2000>>8;DisplayControl::seal(request);
 assert(sizeof(Request)==24 && DisplayControl::decode(&request,sizeof(request),decoded));
 assert(decoded.module==208 && decoded.saved==7);
 request.module=49;request.saved=0;DisplayControl::seal(request);assert(!DisplayControl::decode(&request,sizeof(request),decoded));
 request.action=QueryFuel;request.module=0;DisplayControl::seal(request);assert(DisplayControl::decode(&request,sizeof(request),decoded));
 request.saved=2;DisplayControl::seal(request);assert(!DisplayControl::decode(&request,sizeof(request),decoded));
 response={};response.action=ApplyFuel;response.module=208;response.saved=7;
 FuelCalibration::State fuel;fuel.factor=1.05f;fuel.tracking=1;fuelSnapshot(fuel,response);assert(validPayload(response));
 FuelCalibration::State extracted;assert(fuelState(response,extracted) && extracted.factor==1.05f);
 response.rawLength=0;assert(!validPayload(response));
 response={};response.modules[0].error=8;assert(validPayload(response));response.modules[0].error=9;assert(!validPayload(response));
 puts("Telemetry/control tests passed: fragments, corruption, stale data, ordering, restart, wrap and action retry deduplication.");
}
