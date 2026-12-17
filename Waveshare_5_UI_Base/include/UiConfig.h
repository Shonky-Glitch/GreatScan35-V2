#pragma once
#include "BoardConfig.h"
namespace UiConfig {
constexpr const char* PROJECT_NAME = "Waveshare 5 UI Base";
constexpr const char* BASE_VERSION = "1.0.0";
constexpr int ScreenWidth = BoardConfig::Width, ScreenHeight = BoardConfig::Height;
constexpr uint8_t DefaultBrightness = 80;
constexpr uint32_t RefreshMs = 50, TouchPollMs = 10, DebugMs = 5000;
constexpr int Spacing = 16, HeaderHeight = 64, StatusHeight = 44, NavHeight = 60;
constexpr uint8_t BodyFontScale = 2, HeadingFontScale = 3;
}
