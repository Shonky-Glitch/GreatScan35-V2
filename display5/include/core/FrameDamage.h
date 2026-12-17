#pragma once
#include "BoardConfig.h"
#include <algorithm>
#include <cstring>
#include <cstddef>

// Native-pixel spans where the two PSRAM images can differ. After a swap, copy
// only these spans back into the spare image before drawing the next update.
class FrameDamage {
public:
    void include(int x,int y,int width,int height) {
        if(width<=0 || height<=0) return;
        const int left=std::max(0,x),right=std::min(BoardConfig::Width,x+width);
        const int top=std::max(0,y),bottom=std::min(BoardConfig::Height,y+height);
        if(left>=right) return;
        for(int row=top;row<bottom;++row) {
            rows_[row].left=std::min(int(rows_[row].left),left);
            rows_[row].right=std::max(int(rows_[row].right),right);
        }
    }
    void invalidate() { include(0,0,BoardConfig::Width,BoardConfig::Height); }
    bool empty() const {
        for(const auto& row:rows_) if(row.left<row.right) return false;
        return true;
    }
    size_t synchronize(const uint16_t* current,uint16_t* spare) {
        uint16_t staging[BoardConfig::Width];
        size_t bytes=0;
        for(int y=0;y<BoardConfig::Height;++y) {
            auto& row=rows_[y];
            if(row.left<row.right) {
                const int offset=y*BoardConfig::Width+row.left;
                const size_t length=(row.right-row.left)*sizeof(uint16_t);
                std::memcpy(staging,current+offset,length);
                std::memcpy(spare+offset,staging,length);
                bytes+=length;
            }
            row={};
        }
        return bytes;
    }
private:
    struct Span {int16_t left=BoardConfig::Width,right=0;};
    Span rows_[BoardConfig::Height];
};
