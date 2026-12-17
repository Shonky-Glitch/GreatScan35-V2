#pragma once
#include <map>
#include <string>
#include <vector>
#include <cstring>
namespace TestPreferences {
inline std::map<std::string,std::vector<unsigned char>> values;
inline bool fail=false;
inline unsigned writes=0;
}
class Preferences {
public:
    bool begin(const char*,bool=false) {return !TestPreferences::fail;}
    void end() {}
    bool isKey(const char* key) {auto found=TestPreferences::values.find(key);return found!=TestPreferences::values.end() && !found->second.empty();}
    size_t getBytesLength(const char* key) {return TestPreferences::values[key].size();}
    size_t getBytes(const char* key,void* out,size_t size) {
        const auto& value=TestPreferences::values[key];if(value.size()!=size) return 0;
        std::memcpy(out,value.data(),size);return size;
    }
    size_t putBytes(const char* key,const void* input,size_t size) {
        if(TestPreferences::fail) return 0;
        const auto* data=static_cast<const unsigned char*>(input);TestPreferences::values[key]={data,data+size};++TestPreferences::writes;return size;
    }
};
