#pragma once

#include <cstdint>

#if __has_include("greatscan_local.h")
#include "greatscan_local.h"
#endif
#ifndef GREATSCAN_CENTURY_BATTERY_ADDRESS
#define GREATSCAN_CENTURY_BATTERY_ADDRESS ""
#endif
#ifndef GREATSCAN_CENTURY_BATTERY_ADDRESS_TYPE
#define GREATSCAN_CENTURY_BATTERY_ADDRESS_TYPE 0
#endif

namespace ProjectConfig
{
constexpr const char* kDeviceName = "GreatScan 3.5 V2";
// Phone pages remain available in source; this build dedicates Wi-Fi to display telemetry.
constexpr bool kEnablePhoneDashboard = false;
// The Century battery is no longer installed. Avoid BLE connection searches
// competing with the ESP-NOW display link when the battery is absent.
constexpr bool kEnableCenturyMonitor = false;

constexpr int kCan1RxPin = 6;
constexpr int kCan1TxPin = 7;

constexpr int kCan2CsPin = 10;
constexpr int kCan2SckPin = 12;
constexpr int kCan2MisoPin = 13;
constexpr int kCan2MosiPin = 11;
constexpr int kCan2IrqPin = 3;
constexpr uint32_t kCan2SpiClockHz = 8000000;

constexpr uint32_t kCanBitrate = 500000;
constexpr uint32_t kRequestTimeoutMs = 400;
constexpr uint32_t kResponsePendingTimeoutMs = 5000;
constexpr uint32_t kResponsePendingMaxMs = 10000;
constexpr uint32_t kIsoTpTimeoutMs = 350;
constexpr uint32_t kMinimumTxGapMs = 20;
constexpr uint32_t kBoostPollMs = 100;
constexpr uint32_t kSessionRetryMs = 2000;
constexpr uint32_t kTesterPresentMs = 1500;
constexpr uint32_t kCan2DiscoveryRetryMs = 5000;
constexpr uint32_t kCan2DiscoverySilenceMs = 7000;
constexpr uint32_t kCan2C104ReplyWindowMs = 400;
constexpr uint32_t kCan2C104FourthReplyWindowMs = 600;
constexpr uint32_t kCan2C104FirstDelayMs = 1450;
constexpr uint32_t kCan2C104SecondDelayMs = 2160;
constexpr uint32_t kCan2DiscoveryReplyWindowMs = 1800;
constexpr uint32_t kLiveMetricStaleMs = 2500;
constexpr uint32_t kSlowMetricStaleMs = 7000;
constexpr uint32_t kEngineRunningStaleMs = 5000;
constexpr uint32_t kTripSaveIntervalMs = 60000;
constexpr uint32_t kDtcModuleAccessTimeoutMs = 12000;
constexpr float kTankCapacityL = 80.0f;
constexpr float kInstantEconomyMinimumSpeedKph = 5.0f;
constexpr float kRangeMinimumTripDistanceKm = 1.0f;

constexpr const char* kApSsid = "GreatScan-3.5-V2";
constexpr const char* kApPassword = "GreatScan35";
// Private device selection lives in the ignored greatscan_local.h file.
// An empty address disables the Century monitor on an unconfigured checkout.
constexpr const char* kCenturyBatteryAddress = GREATSCAN_CENTURY_BATTERY_ADDRESS;
constexpr uint8_t kCenturyBatteryAddressType = GREATSCAN_CENTURY_BATTERY_ADDRESS_TYPE;
constexpr uint32_t kCenturyPollMs = 1000;
constexpr uint32_t kCenturyStaleMs = 5000;
constexpr uint32_t kCenturyReconnectMs = 15000;
constexpr uint8_t kApIpA = 192;
constexpr uint8_t kApIpB = 168;
constexpr uint8_t kApIpC = 8;
constexpr uint8_t kApIpD = 1;
}
