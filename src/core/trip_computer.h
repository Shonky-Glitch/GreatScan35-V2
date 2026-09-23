#pragma once

#include <cstdint>

struct TripSample
{
    bool engineRunning = false;
    bool speedValid = false;
    float speedKph = 0.0f;
    bool fuelRateValid = false;
    float fuelRateLph = 0.0f;
    bool boostValid = false;
    float boostKpa = 0.0f;
    bool egt12Valid = false;
    float egt12C = 0.0f;
    bool egt13Valid = false;
    float egt13C = 0.0f;
    bool coolantValid = false;
    float coolantC = 0.0f;
    bool railPressureValid = false;
    float railPressureMpa = 0.0f;
};

struct TripAccumulator
{
    double distanceKm = 0.0;
    double fuelUsedL = 0.0;
    uint64_t elapsedMs = 0;
    uint64_t movingMs = 0;
    float maxBoostKpa = 0.0f;
    float maxEgt12C = 0.0f;
    float maxEgt13C = 0.0f;
    float maxCoolantC = 0.0f;
    float maxRailPressureMpa = 0.0f;
    bool hasBoost = false;
    bool hasEgt12 = false;
    bool hasEgt13 = false;
    bool hasCoolant = false;
    bool hasRailPressure = false;
};

class TripComputer
{
public:
    void begin(uint32_t nowMs);
    void tick(uint32_t nowMs, const TripSample& sample);
    void resetTripA();
    void resetTripB();
    void restoreTripA(const TripAccumulator& saved);
    void restoreTripB(const TripAccumulator& saved);

    const TripAccumulator& currentDrive() const { return currentDrive_; }
    const TripAccumulator& tripA() const { return tripA_; }
    const TripAccumulator& tripB() const { return tripB_; }
    bool currentDriveActive() const { return currentDriveActive_; }

    static double averageEconomyLPer100Km(const TripAccumulator& trip);
    static double averageSpeedKph(const TripAccumulator& trip);

private:
    static void accumulate(TripAccumulator& trip, uint32_t elapsedMs, const TripSample& sample);

    TripAccumulator currentDrive_{};
    TripAccumulator tripA_{};
    TripAccumulator tripB_{};
    uint32_t lastTickMs_ = 0;
    bool initialized_ = false;
    bool engineWasRunning_ = false;
    bool currentDriveActive_ = false;
};
