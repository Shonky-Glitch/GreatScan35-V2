#pragma once
#include "BoardConfig.h"
namespace UiConfig {
constexpr const char* PROJECT_NAME = "Waveshare 5 UI Base";
constexpr const char* BASE_VERSION = "1.0.0";
constexpr const char* DashboardTitle = "SHONKYMCSHONK";
constexpr int ScreenWidth = BoardConfig::Width, ScreenHeight = BoardConfig::Height;
constexpr uint8_t DefaultBrightness = 80;
constexpr uint32_t RefreshMs = 50, AnimationFrameMs = 16, TouchPollMs = 5, DebugMs = 5000;
constexpr int Spacing = 16, HeaderHeight = 48, StatusHeight = 44, NavHeight = 84;
constexpr int GridColumns = 3, GridRows = 3, CardsPerPanel = GridColumns * GridRows;
constexpr int FooterHeight = 52, InfoFooterHeight = 36, ButtonHeight = 44, FooterButtonWidth = 224;
constexpr int SwipeDistance = 64;
constexpr uint32_t SlideMs = 240;
constexpr uint32_t DpfFallingHoldMs = 120000;
constexpr uint8_t BodyFontScale = 2, HeadingFontScale = 3;
}
