#pragma once
#include <stdint.h>
struct Bounds {
    int16_t x, y, w, h;
    bool contains(int px, int py) const { return px >= x && py >= y && px < x+w && py < y+h; }
};
enum class ConnectionState { Disconnected, Connecting, Connected };
enum class StatusState { Unknown, Ok, Warning, Error };
struct NumericValue { const char* title; float value; const char* units; bool valid; };
struct TextValue { const char* title; const char* value; };
struct ProgressState { float fraction; StatusState status; };
