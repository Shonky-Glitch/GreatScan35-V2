#pragma once
#include <stdint.h>
#include "BoardConfig.h"
namespace CoordinateMapping {
struct Point { int x, y; };
inline constexpr int width(uint8_t r) { return (r & 1) ? BoardConfig::Height : BoardConfig::Width; }
inline constexpr int height(uint8_t r) { return (r & 1) ? BoardConfig::Width : BoardConfig::Height; }
inline constexpr Point toNative(int x, int y, uint8_t r) {
    switch (r & 3) {
        case 1: return {BoardConfig::Width-1-y, x};
        case 2: return {BoardConfig::Width-1-x, BoardConfig::Height-1-y};
        case 3: return {y, BoardConfig::Height-1-x};
        default: return {x,y};
    }
}
inline constexpr Point fromNative(int x, int y, uint8_t r) {
    switch (r & 3) {
        case 1: return {y, BoardConfig::Width-1-x};
        case 2: return {BoardConfig::Width-1-x, BoardConfig::Height-1-y};
        case 3: return {BoardConfig::Height-1-y, x};
        default: return {x,y};
    }
}
inline constexpr Point fromTouch(int x, int y, int rawWidth, int rawHeight, uint8_t r) {
    if (BoardConfig::TouchSwapXY) { int t=x; x=y; y=t; t=rawWidth; rawWidth=rawHeight; rawHeight=t; }
    x = x < 0 ? 0 : (x >= rawWidth ? rawWidth-1 : x);
    y = y < 0 ? 0 : (y >= rawHeight ? rawHeight-1 : y);
    x = rawWidth > 1 ? int(int64_t(x)*(BoardConfig::Width-1)/(rawWidth-1)) : 0;
    y = rawHeight > 1 ? int(int64_t(y)*(BoardConfig::Height-1)/(rawHeight-1)) : 0;
    if (BoardConfig::TouchInvertX) x = BoardConfig::Width-1-x;
    if (BoardConfig::TouchInvertY) y = BoardConfig::Height-1-y;
    return fromNative(x,y,r);
}
}
