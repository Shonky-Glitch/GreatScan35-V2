#pragma once
#include <string>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <sstream>
#include <type_traits>
constexpr int HEX=16;
using std::max;
class String: public std::string {
public:
 using std::string::string;
 String(const std::string& value):std::string(value) {}
 String(float value,unsigned decimals) { char b[80]; snprintf(b,sizeof(b),"%.*f",int(decimals),double(value)); assign(b); }
 template<class T,typename std::enable_if<std::is_integral<T>::value,int>::type=0>
 String(T value,unsigned base=10) { std::ostringstream out; if(base==16) out<<std::hex; out<<value; assign(out.str()); }
 int indexOf(char c,unsigned start=0) const { auto at=find(c,start); return at==npos?-1:int(at); }
 String substring(unsigned start,unsigned end) const { return substr(start,end-start); }
};
extern uint32_t testNow;
inline uint32_t millis() { return testNow; }
template<class T> T constrain(T value,T low,T high) { return std::min(high,std::max(low,value)); }
