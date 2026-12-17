#pragma once
#include <Arduino.h>
constexpr int WIFI_STA=1;
struct WiFiMock {void persistent(bool) {} void mode(int) {} void disconnect() {}};
inline WiFiMock WiFi;
using portMUX_TYPE=int;
constexpr int portMUX_INITIALIZER_UNLOCKED=0;
inline void portENTER_CRITICAL(int*) {} inline void portEXIT_CRITICAL(int*) {}
