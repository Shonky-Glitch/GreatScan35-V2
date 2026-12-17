#pragma once
#include "isotp.h"
#include <cstdint>
#include <cstddef>
namespace ObdVin {
enum class State : uint8_t { NotRead, Reading, Available, NoResponse, Unsupported, Error, Conflict, Cancelled };
bool valid(const uint8_t* vin,size_t length);
const char* stateName(State state);
class Reader {
public:
 using Send=bool (*)(void*,uint32_t,const uint8_t*,size_t);
 bool start(uint32_t now);
 void clear();
 void cancel();
 void tick(uint32_t now,Send send,void* context,bool maySend);
 bool onFrame(uint32_t id,const uint8_t* data,size_t length,uint32_t now,Send send,void* context);
 bool active() const {return state_==State::Reading;}
 State state() const {return state_;}
 const char* vin() const {return state_==State::Available?vin_:"";}
 uint32_t sourceId() const {return source_;}
 uint32_t startedMs() const {return started_;}
private:
 struct Channel {IsoTpReassembler transport;bool done=false,pending=false;uint32_t last=0;};
 Channel channels_[8];
 State state_=State::NotRead;
 bool sent_=false,found_=false,conflict_=false,error_=false,unsupported_=false;
 uint32_t started_=0,sentMs_=0,source_=0;
 char vin_[18]={};
 void finish();
};
}
