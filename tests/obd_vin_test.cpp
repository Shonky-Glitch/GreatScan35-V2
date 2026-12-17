#include "../src/core/obd_vin.h"
#include "../shared/display_control.h"
#include "../src/core/vehicle_mode.h"
#include <cassert>
#include <cstring>
#include <vector>
#include <array>
#include <cstdio>
using namespace ObdVin;
struct Frame {uint32_t id;std::array<uint8_t,8> bytes;};
std::vector<Frame> frames;
bool fail=false;
bool send(void*,uint32_t id,const uint8_t* bytes,size_t length) {
 assert(length==8);Frame f{id,{}};std::memcpy(f.bytes.data(),bytes,8);frames.push_back(f);return !fail;
}
void reply(Reader& r,uint32_t id,const char* vin,uint32_t now) {
 uint8_t p[20]={0x49,2,1};std::memcpy(p+3,vin,17);
 uint8_t ff[8]={0x10,20};std::memcpy(ff+2,p,6);
 assert(r.onFrame(id,ff,8,now,send,nullptr));
 assert(frames.back().id==id-8 && frames.back().bytes[0]==0x30);
 uint8_t cf[8]={0x21};std::memcpy(cf+1,p+6,7);assert(r.onFrame(id,cf,8,now+5,send,nullptr));
 cf[0]=0x22;std::memcpy(cf+1,p+13,7);assert(r.onFrame(id,cf,8,now+10,send,nullptr));
}
int main() {
 Reader r;const char* vin="MPBUMFF50GX123456";
 assert(valid(reinterpret_cast<const uint8_t*>(vin),17));
 assert(!valid(reinterpret_cast<const uint8_t*>("MPBUMFF5OGX123456"),17));
 assert(!valid(reinterpret_cast<const uint8_t*>(vin),16));
 assert(r.start(100));assert(!r.start(101));r.tick(100,send,nullptr,false);assert(frames.empty());
 r.tick(120,send,nullptr,true);assert(frames.size()==1 && frames[0].id==0x7DF && frames[0].bytes[0]==2 && frames[0].bytes[1]==9 && frames[0].bytes[2]==2);
 assert(VehicleProfile::allowsFrame(VehicleProfile::GenericObd,true,0,frames[0].id,frames[0].bytes.data(),8));
 assert(!VehicleProfile::allowsFrame(VehicleProfile::GenericObd,false,0,frames[0].id,frames[0].bytes.data(),8));
 auto wrong=frames[0].bytes;wrong[2]=3;assert(!VehicleProfile::allowsFrame(VehicleProfile::GenericObd,true,0,0x7DF,wrong.data(),8));
 uint8_t unrelated[8]={3,0x49,4,1};assert(!r.onFrame(0x7E8,unrelated,8,150,send,nullptr));
 reply(r,0x7E8,vin,200);reply(r,0x7E9,vin,250);
 r.tick(870,send,nullptr,false);assert(r.state()==State::Available && !strcmp(r.vin(),vin) && r.sourceId()==0x7E8);
 DisplayControl::Response snapshot;DisplayControl::vinSnapshot(r,snapshot);assert(DisplayControl::validPayload(snapshot));
 snapshot.raw[4]='I';assert(!DisplayControl::validPayload(snapshot));snapshot.raw[4]='M';snapshot.rawLength=16;assert(!DisplayControl::validPayload(snapshot));
 assert(r.start(1000) && !*r.vin());r.tick(1000,send,nullptr,true);
 reply(r,0x7E8,vin,1050);reply(r,0x7E9,"MPBUMFF50GX123457",1100);r.tick(1750,send,nullptr,false);assert(r.state()==State::Conflict && !*r.vin());
 assert(r.start(2000));r.tick(2000,send,nullptr,true);r.tick(2750,send,nullptr,false);assert(r.state()==State::NoResponse && !*r.vin());
 uint8_t pending[8]={3,0x7F,9,0x78};
 assert(r.start(3000));r.tick(3000,send,nullptr,true);assert(r.onFrame(0x7E9,pending,8,3100,send,nullptr));r.tick(3750,send,nullptr,false);assert(r.active());
 reply(r,0x7E9,vin,4000);r.tick(4020,send,nullptr,false);assert(r.state()==State::Available);
 assert(r.start(5000));r.tick(5000,send,nullptr,true);r.onFrame(0x7E8,pending,8,5100,send,nullptr);r.tick(10100,send,nullptr,false);assert(r.state()==State::Error);
 assert(r.start(11000));r.tick(11000,send,nullptr,true);pending[3]=0x11;r.onFrame(0x7E8,pending,8,11050,send,nullptr);r.tick(11750,send,nullptr,false);assert(r.state()==State::Unsupported);
 assert(r.start(12000));r.tick(12000,send,nullptr,true);
 uint8_t ff[8]={0x10,20,0x49,2,1,'M','P','B'};r.onFrame(0x7E8,ff,8,12050,send,nullptr);r.tick(12800,send,nullptr,false);assert(r.state()==State::Error);
 assert(r.start(13000));r.tick(13000,send,nullptr,true);r.onFrame(0x7E8,ff,8,13050,send,nullptr);
 uint8_t badSequence[8]={0x22};r.onFrame(0x7E8,badSequence,8,13060,send,nullptr);r.tick(13750,send,nullptr,false);assert(r.state()==State::Error);
 assert(r.start(14000));r.tick(14000,send,nullptr,true);r.cancel();assert(r.state()==State::Cancelled && !*r.vin());assert(!r.onFrame(0x7E8,ff,8,14010,send,nullptr));
 assert(r.start(15000));fail=true;r.tick(15000,send,nullptr,true);fail=false;assert(r.state()==State::Error);
 r.clear();assert(r.state()==State::NotRead && !*r.vin());
 assert(r.start(0xFFFFFF00));r.tick(0xFFFFFF00,send,nullptr,true);reply(r,0x7E8,vin,0xFFFFFF10);r.tick(0x200,send,nullptr,false);assert(r.state()==State::Available);
 puts("VIN tests passed: request gate, multi-frame replies, ECU agreement/conflict, pending, malformed, timeouts, cancel, reread and clock wrap.");
}
