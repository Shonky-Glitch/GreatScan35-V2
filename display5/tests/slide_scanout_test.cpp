#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "core/SlideScanout.h"
#undef assert
#define assert(condition) do {if(!(condition)) {std::fprintf(stderr,"Assertion failed at line %d: %s\n",__LINE__,#condition);std::exit(1);}} while(false)

int main() {
    constexpr int pixels=BoardConfig::Width*BoardConfig::Height,top=64,height=416;
    std::vector<uint16_t> original(pixels),incoming(pixels),output(pixels+2);
    for(int i=0;i<pixels;++i) original[i]=uint16_t(i%65521);
    for(uint8_t rotation=0;rotation<4;++rotation) for(bool forward:{false,true}) {
        const int width=CoordinateMapping::width(rotation);
        for(int i=0;i<pixels;++i) {
            const auto p=CoordinateMapping::fromNative(i%BoardConfig::Width,i/BoardConfig::Width,rotation);
            incoming[i]=(p.y>=top && p.y<top+height)?uint16_t(original[i]^0xA55A):original[i];
        }
        SlideScanout scanout;scanout.setFramebuffer(original.data());
        assert(scanout.prepare(incoming.data(),top,height,rotation));
        auto verify=[&](int offset,bool active) {
            assert(output.front()==0xBEEF && output.back()==0xBEEF);
            for(int i=0;i<pixels;++i) {
                const auto p=CoordinateMapping::fromNative(i%BoardConfig::Width,i/BoardConfig::Width,rotation);
                auto expected=original[i];
                if(active && p.y>=top && p.y<top+height) {
                    int x=forward?p.x+offset:p.x-offset;
                    const bool next=x<0 || x>=width;
                    x=(x+width)%width;
                    const auto source=CoordinateMapping::toNative(x,p.y,rotation);
                    expected=(next?incoming:original)[source.y*BoardConfig::Width+source.x];
                }
                assert(output[i+1]==expected);
            }
        };
        auto fillFrame=[&]() {
            output.front()=output.back()=0xBEEF;
            // Deliberately split scan lines and the fixed/gauge boundaries.
            for(int at=0;at<pixels;) {
                const int count=std::min(pixels-at,at%2?17713:731);
                scanout.fill(output.data()+at+1,at,count);at+=count;
            }
        };
        fillFrame();verify(0,false);
        for(int offset:{0,1,width/4,width/2,width-1}) {
            scanout.request(offset,forward);fillFrame();verify(offset,true);
            assert(!scanout.finish()); // A partial image must never become the backing buffer.
        }
        // Publishing another offset midway through a frame applies to the next
        // complete frame, including when a bounce chunk straddles scan lines.
        scanout.request(width/4,forward);
        scanout.fill(output.data()+1,0,731);
        scanout.request(width/2,forward);
        scanout.fill(output.data()+732,731,pixels-731);
        verify(width/4,true);
        fillFrame();verify(width/2,true);
        scanout.request(width,forward);
        assert(!scanout.finish()); // Wait for the final position to be latched.
        scanout.fill(output.data()+1,0,731);
        assert(!scanout.finish()); // Buffer swap waits for a new normal frame too.
        assert(!scanout.prepare(original.data(),top,height,rotation));
        scanout.fill(output.data()+732,731,pixels-731);verify(width,true);
        fillFrame();assert(scanout.finish());assert(scanout.framebuffer()==incoming.data());
        for(int i=0;i<pixels;++i) assert(output[i+1]==incoming[i]);
        // The former image can be reused immediately after the acknowledged swap.
        assert(scanout.prepare(original.data(),top,height,rotation));
        scanout.request(width,!forward);fillFrame();assert(!scanout.finish());
        fillFrame();assert(scanout.finish());assert(scanout.framebuffer()==original.data());
        // Diagnostic repaints switch directly at the next frame boundary, with
        // no animation state or second acknowledgement cycle.
        assert(scanout.prepare(incoming.data(),top,height,rotation));
        scanout.fill(output.data()+1,0,731);
        assert(scanout.present() && !scanout.finishPresentation());
        assert(!scanout.prepare(original.data(),top,height,rotation));
        scanout.fill(output.data()+732,731,pixels-731);
        for(int i=0;i<pixels;++i) assert(output[i+1]==original[i]);
        fillFrame();assert(scanout.finishPresentation());
        for(int i=0;i<pixels;++i) assert(output[i+1]==incoming[i]);
        assert(scanout.prepare(original.data(),top,height,rotation));
        assert(scanout.present() && !scanout.finishPresentation());
        fillFrame();assert(scanout.finishPresentation());
        for(int i=0;i<pixels;++i) assert(output[i+1]==original[i]);
    }
    int previous=-1;
    for(uint32_t t=0;t<=240;++t) {
        const int offset=SlideTransition::easedOffset(t,240,1024);
        assert(offset>=previous && offset<=1024);previous=offset;
    }
    assert(SlideTransition::easedOffset(0,240,1024)==0);
    assert(SlideTransition::easedOffset(60,240,1024)==160);
    assert(SlideTransition::easedOffset(120,240,1024)==512);
    assert(SlideTransition::easedOffset(240,240,1024)==1024);
    puts("5B scanout tests passed: complete-frame latching, both directions, all rotations, fixed chrome, split rows and acknowledged buffer reuse.");
}
