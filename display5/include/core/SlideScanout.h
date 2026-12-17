#pragma once
#include "core/CoordinateMapping.h"
#include "core/SlideTransition.h"
#include <atomic>

// One producer (UI task), one consumer (LCD bounce-buffer callback). Both images
// remain immutable until the consumer acknowledges the return to normal scanout.
class SlideScanout {
public:
    void setFramebuffer(uint16_t* buffer) { framebuffer_.store(buffer,std::memory_order_release); }
    uint16_t* framebuffer() const { return framebuffer_.load(std::memory_order_acquire); }
    bool slidingFrame() const {return frame_.command&Active;} // Consumer callback only.
    const uint16_t* normalPrefetch(int position) const {return slidingFrame()?nullptr:frame_.base+position;}
    bool prepare(uint16_t* incoming,int top,int height,uint8_t rotation) {
        if(finishing_ || presenting_ || requested_.load(std::memory_order_acquire) || applied_.load(std::memory_order_acquire)) return false;
        previous_=framebuffer();next_=incoming;top_=top;height_=height;rotation_=rotation&3;
        return true;
    }
    bool present() {
        if(finishing_ || presenting_ || requested_.load(std::memory_order_acquire) || applied_.load(std::memory_order_acquire)) return false;
        // A direct repaint only needs one normal frame-boundary pointer change.
        // The prior frame continues reading its latched pointer until then.
        setFramebuffer(next_);presenting_=true;return true;
    }
    bool finishPresentation() {
        if(!presenting_ || appliedFramebuffer_.load(std::memory_order_acquire)!=next_) return false;
        presenting_=false;return true;
    }
    void request(int offset,bool forward) {
        if(finishing_) return;
        const auto distance=uint32_t(std::max(0,std::min(CoordinateMapping::width(rotation_),offset)));
        requested_.store(Active|(forward?Forward:0)|distance,std::memory_order_release);
    }
    bool finish() {
        if(!finishing_) {
            const auto command=requested_.load(std::memory_order_acquire);
            if(!(command&Active) || int(command&Distance)!=CoordinateMapping::width(rotation_) ||
               applied_.load(std::memory_order_acquire)!=command) return false;
            // The final image is already on screen. Swap the backing images;
            // do not copy it over the image currently being scanned.
            setFramebuffer(next_);
            requested_.store(0,std::memory_order_release);finishing_=true;
        }
        if(applied_.load(std::memory_order_acquire)) return false;
        finishing_=false;return true;
    }
    // The driver calls this for consecutive native pixels. Latch once at pixel
    // zero, so publishing a new position midway through a frame cannot tear it.
    void fill(uint16_t* destination,int position,int count) {
        if(position==0) {
            frame_.command=requested_.load(std::memory_order_acquire);
            frame_.base=(frame_.command&Active)?previous_:framebuffer();
            if(frame_.command&Active) {
                frame_.next=next_;frame_.top=top_;frame_.height=height_;frame_.rotation=rotation_;
            } else appliedFramebuffer_.store(frame_.base,std::memory_order_release);
            applied_.store(frame_.command,std::memory_order_release);
        }
        if(!(frame_.command&Active)) {
            std::memcpy(destination,frame_.base+position,count*sizeof(uint16_t));return;
        }
        while(count>0) {
            const int x=position%BoardConfig::Width,y=position/BoardConfig::Width;
            const int length=std::min(count,BoardConfig::Width-x);
            fillSpan(destination,x,y,length);
            destination+=length;position+=length;count-=length;
        }
    }
private:
    static constexpr uint32_t Active=1u<<31,Forward=1u<<30,Distance=0xFFFF;
    // Only aligned 32-bit loads/stores cross task/ISR boundaries on ESP32-S3;
    // no read/modify/write operation or library lock is used in the callback.
    std::atomic<uint16_t*> framebuffer_{nullptr};
    std::atomic<const uint16_t*> appliedFramebuffer_{nullptr};
    std::atomic<uint32_t> requested_{0},applied_{0};
    uint16_t *previous_=nullptr,*next_=nullptr;
    int top_=0,height_=0;uint8_t rotation_=0;bool finishing_=false,presenting_=false;
    struct Frame {
        const uint16_t *base=nullptr,*next=nullptr;
        uint32_t command=0;int top=0,height=0;uint8_t rotation=0;
    } frame_;
    void fillSpan(uint16_t* destination,int x,int y,int count) const {
        const int stride=BoardConfig::Width;
        const auto* base=frame_.base+y*stride;
        if(!(frame_.command&Active)) { std::memcpy(destination,base+x,count*sizeof(uint16_t));return; }
        const int offset=frame_.command&Distance;
        const bool forward=bool(frame_.command&Forward)^(frame_.rotation>=2);
        if(!(frame_.rotation&1)) {
            const int top=frame_.rotation==0?frame_.top:BoardConfig::Height-frame_.top-frame_.height;
            if(y<top || y>=top+frame_.height) std::memcpy(destination,base+x,count*sizeof(uint16_t));
            else SlideTransition::span(destination,base,frame_.next+y*stride,stride,x,count,offset,forward);
            return;
        }
        // Portrait swipes move along native rows, within the rotated gauge strip.
        const int left=frame_.rotation==1?stride-frame_.top-frame_.height:frame_.top;
        const int begin=std::max(x,left),end=std::min(x+count,left+frame_.height);
        if(begin>=end) {std::memcpy(destination,base+x,count*sizeof(uint16_t));return;}
        if(begin>x) std::memcpy(destination,base+x,(begin-x)*sizeof(uint16_t));
        int source=forward?y+offset:y-offset;
        const auto* image=frame_.base;
        if(source<0) {source+=BoardConfig::Height;image=frame_.next;}
        else if(source>=BoardConfig::Height) {source-=BoardConfig::Height;image=frame_.next;}
        std::memcpy(destination+begin-x,image+source*stride+begin,(end-begin)*sizeof(uint16_t));
        if(end<x+count) std::memcpy(destination+end-x,base+end,(x+count-end)*sizeof(uint16_t));
    }
};
