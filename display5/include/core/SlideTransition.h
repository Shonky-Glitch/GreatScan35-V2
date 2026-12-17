#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>

namespace SlideTransition {
inline int easedOffset(uint32_t elapsed,uint32_t duration,int width) {
    if(elapsed>=duration) return width;
    const uint64_t t=uint64_t(elapsed)*1024/duration;
    return int(uint64_t(width)*t*t*(3072-2*t)/(1024ull*1024*1024));
}
// Copy a span directly into the LCD's SRAM bounce buffer, without an intermediate frame.
inline void span(uint16_t* destination,const uint16_t* previous,const uint16_t* next,int width,int left,int count,int offset,bool forward) {
    offset=std::max(0,std::min(width,offset));
    const int split=forward?width-offset:offset;
    const int first=std::max(0,std::min(count,split-left));
    const auto* a=forward?previous+offset:next+width-offset;
    const auto* b=forward?next:previous;
    if(first) std::memcpy(destination,a+left,first*sizeof(uint16_t));
    if(count>first) std::memcpy(destination+first,b+left+first-split,(count-first)*sizeof(uint16_t));
}
// Compose one content row. Header, footer and navigation are outside this region.
inline void row(uint16_t* destination,const uint16_t* previous,const uint16_t* next,int width,int offset,bool forward) {
    span(destination,previous,next,width,0,width,offset,forward);
}
}
