// Compile-only tests: static_assert failures fail the compiler without a connected board.
// xtensa-esp32s3-elf-g++ -std=c++17 -Iinclude -c tests/coordinate_mapping.cpp -o mapping.o
#include "core/CoordinateMapping.h"
using namespace CoordinateMapping;
constexpr bool roundTrips() {
    for (uint8_t r=0;r<4;++r) {
        for (int y=0;y<height(r);y+=47) {
            for (int x=0;x<width(r);x+=53) {
                auto native=toNative(x,y,r);
                if (native.x<0 || native.x>=BoardConfig::Width || native.y<0 || native.y>=BoardConfig::Height) return false;
                auto logical=fromNative(native.x,native.y,r);
                if (logical.x!=x || logical.y!=y) return false;
            }
        }
        auto end=toNative(width(r)-1,height(r)-1,r);
        auto inverse=fromNative(end.x,end.y,r);
        if (inverse.x!=width(r)-1 || inverse.y!=height(r)-1) return false;
    }
    return true;
}
static_assert(roundTrips(),"Drawing and touch transforms must be exact inverses");
static_assert(fromNative(0,0,0).x==0 && fromNative(1023,599,0).y==599,"Landscape corners");
static_assert(fromNative(0,0,1).x==0 && fromNative(0,0,1).y==1023,"90 degree corner");
static_assert(fromNative(1023,599,1).x==599 && fromNative(1023,599,1).y==0,"90 degree opposite corner");
static_assert(fromNative(0,0,2).x==1023 && fromNative(0,0,2).y==599,"180 degree corner");
static_assert(fromNative(0,0,3).x==599 && fromNative(0,0,3).y==0,"270 degree corner");
static_assert(fromTouch(799,479,800,480,0).x==1023 && fromTouch(799,479,800,480,0).y==599,"GT911 resolution scaling");
static_assert(fromTouch(-1,-1,1024,600,0).x==0 && fromTouch(-1,-1,1024,600,0).y==0,"Low coordinate clipping");
static_assert(fromTouch(3000,3000,1024,600,0).x==1023 && fromTouch(3000,3000,1024,600,0).y==599,"High coordinate clipping");
