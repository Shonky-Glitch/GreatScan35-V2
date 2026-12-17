#include <cassert>
#include <array>
#include <cstdio>
#include "core/SlideTransition.h"

int main() {
    constexpr int width=12;
    std::array<uint16_t,width> previous{},next{};
    for(int x=0;x<width;++x) {previous[x]=100+x;next[x]=200+x;}
    for(bool forward:{false,true}) for(int offset:{-1,0,1,5,11,12,13}) {
        std::array<uint16_t,width+2> output;
        output.fill(0xBEEF);
        SlideTransition::row(output.data()+1,previous.data(),next.data(),width,offset,forward);
        assert(output.front()==0xBEEF && output.back()==0xBEEF);
        const int distance=std::max(0,std::min(width,offset));
        for(int x=0;x<width;++x) {
            const int source=forward?x+distance:x-distance;
            const uint16_t expected=source<0?next[width+source]:source>=width?next[source-width]:previous[source];
            assert(output[x+1]==expected);
        }
    }
    puts("5B slide tests passed: both directions, complete frames, partial frames and bounded writes.");
}
