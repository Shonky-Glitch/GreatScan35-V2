#pragma once
#include <cstddef>
#include <cstdint>
namespace VehicleProfile {
enum Mode : uint8_t { GenericObd=0, Ranger=1 };
inline bool valid(uint8_t mode) { return mode<=Ranger; }
inline const char* name(Mode mode) { return mode==GenericObd?"Generic OBD":"Ranger"; }
// A final transmit gate also protects against accidentally calling a Ford sender.
// Generic mode is quiet outside an explicitly started OBD scan.
inline bool allowsFrame(Mode mode,bool scanActive,uint8_t bus,uint32_t id,const uint8_t* data,size_t length) {
    if(mode==Ranger) return true;
    if(mode!=GenericObd || !scanActive || bus!=0 || !data || length!=8) return false;
    if(id==0x7DF && data[0]==1 && (data[1]==3 || data[1]==7 || data[1]==10)) {
        for(size_t i=2;i<8;++i) if(data[i]) return false;
        return true;
    }
    if(id==0x7DF && data[0]==2 && data[1]==9 && data[2]==2) {
        for(size_t i=3;i<8;++i) if(data[i]) return false;
        return true;
    }
    if(id>=0x7E0 && id<=0x7E7 && (data[0]==0x30 || data[0]==0x32) && data[1]==0 && (data[2]==0 || data[2]==5)) {
        for(size_t i=3;i<8;++i) if(data[i]) return false;
        return true;
    }
    return false;
}
}
