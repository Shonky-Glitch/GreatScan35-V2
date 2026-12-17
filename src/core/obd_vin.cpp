#include "obd_vin.h"
#include <cstring>
namespace ObdVin {
bool valid(const uint8_t* vin,size_t length) {
 if(!vin || length!=17) return false;
 for(size_t i=0;i<length;++i) {
  const auto c=vin[i];
  if(!((c>='0' && c<='9') || (c>='A' && c<='Z' && c!='I' && c!='O' && c!='Q'))) return false;
 }
 return true;
}
const char* stateName(State state) {
 static const char* names[]={"Not read / tap READ VIN","Reading VIN...","VIN received","No VIN response / ignition ON","VIN read unsupported","VIN read failed / retry","Conflicting ECU VINs / retry","VIN read cancelled"};
 return static_cast<uint8_t>(state)<8?names[static_cast<uint8_t>(state)]:"VIN read failed";
}
void Reader::clear() {
 for(auto& c:channels_) {c.transport.reset();c.done=c.pending=false;c.last=0;}
 state_=State::NotRead;sent_=found_=conflict_=error_=unsupported_=false;
 started_=sentMs_=source_=0;std::memset(vin_,0,sizeof(vin_));
}
bool Reader::start(uint32_t now) {if(active()) return false;clear();state_=State::Reading;started_=now;return true;}
void Reader::cancel() {if(active()) {clear();state_=State::Cancelled;}}
void Reader::finish() {
 state_=conflict_?State::Conflict:found_?State::Available:error_?State::Error:unsupported_?State::Unsupported:State::NoResponse;
 if(state_!=State::Available) {std::memset(vin_,0,sizeof(vin_));source_=0;}
}
void Reader::tick(uint32_t now,Send send,void* context,bool maySend) {
 if(!active()) return;
 if(!sent_) {
  if(!maySend) return;
  const uint8_t request[8]={2,9,2,0,0,0,0,0};
  if(!send || !send(context,0x7DF,request,8)) {error_=true;finish();return;}
  sent_=true;sentMs_=now;return;
 }
 const bool absolute=uint32_t(now-sentMs_)>=10000;
 bool waiting=false;
 for(auto& c:channels_) {
  if(c.done) continue;
  if((c.transport.active() && (absolute || c.transport.expire(now,350))) ||
     (c.pending && (absolute || uint32_t(now-c.last)>=5000))) {
   c.done=true;c.pending=false;c.transport.reset();error_=true;
  }
  waiting|=c.pending || c.transport.active();
 }
 if(!waiting && uint32_t(now-sentMs_)>=750) finish();
}
bool Reader::onFrame(uint32_t id,const uint8_t* data,size_t length,uint32_t now,Send send,void* context) {
 if(!active() || !sent_ || id<0x7E8 || id>0x7EF || !data || !length || length>8) return false;
 auto& c=channels_[id-0x7E8];if(c.done) return false;
 const uint8_t type=data[0]>>4;const size_t offset=type==0?1:type==1?2:0;
 if(offset) {
  if(length<=offset+1 || !((data[offset]==0x49 && data[offset+1]==2) || (data[offset]==0x7F && data[offset+1]==9))) return false;
 } else if(type!=2 || !c.transport.active()) return false;
 if(uint32_t(now-sentMs_)>=10000 || (c.pending && uint32_t(now-c.last)>=5000) ||
    (c.transport.active() && c.transport.expire(now,350))) {
  c.done=true;c.pending=false;c.transport.reset();error_=true;return true;
 }
 const auto result=c.transport.ingest(id,data,length,now);c.last=now;
 if(result==IsoTpReassembler::Result::Started) {
  c.pending=false;const uint8_t fc[8]={0x30,0,5,0,0,0,0,0};
  if(!send || !send(context,id-8,fc,8)) {c.done=true;c.transport.reset();error_=true;}
 } else if(result==IsoTpReassembler::Result::Overflow || result==IsoTpReassembler::Result::Error) {
  if(result==IsoTpReassembler::Result::Overflow) {const uint8_t fc[8]={0x32,0,0,0,0,0,0,0};if(send) send(context,id-8,fc,8);}
  c.done=true;c.pending=false;c.transport.reset();error_=true;
 } else if(result==IsoTpReassembler::Result::Complete) {
  const auto p=c.transport.payload();const auto n=c.transport.payloadLength();
  if(n==3 && p[0]==0x7F && p[1]==9 && p[2]==0x78) {c.pending=true;c.transport.reset();return true;}
  c.done=true;c.pending=false;
  if(n==20 && p[0]==0x49 && p[1]==2 && p[2]==1 && valid(p+3,17)) {
   if(found_ && std::memcmp(vin_,p+3,17)) conflict_=true;
   else if(!found_) {std::memcpy(vin_,p+3,17);vin_[17]=0;source_=id;found_=true;}
  } else if(n==3 && p[0]==0x7F && p[1]==9 && (p[2]==0x11 || p[2]==0x12 || p[2]==0x31)) unsupported_=true;
  else error_=true;
 }
 return true;
}
}
