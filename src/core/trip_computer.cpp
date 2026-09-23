#include "trip_computer.h"

#include <algorithm>

namespace
{
constexpr float kMovingThresholdKph = 1.0f;
constexpr uint32_t kMaximumIntegrationStepMs = 1000U;
constexpr double kMinimumEconomyDistanceKm = 0.1;

void updatePeak(float& peak, bool& hasPeak, const bool valid, const float value)
{
    if (!valid)
    {
        return;
    }
    if (!hasPeak || value > peak)
    {
        peak = value;
        hasPeak = true;
    }
}
}

void TripComputer::begin(const uint32_t nowMs)
{
    lastTickMs_ = nowMs;
    initialized_ = true;
    engineWasRunning_ = false;
    currentDriveActive_ = false;
}

void TripComputer::tick(const uint32_t nowMs, const TripSample& sample)
{
    if (!initialized_)
    {
        begin(nowMs);
    }

    uint32_t elapsedMs = static_cast<uint32_t>(nowMs - lastTickMs_);
    lastTickMs_ = nowMs;
    elapsedMs = std::min(elapsedMs, kMaximumIntegrationStepMs);

    if (sample.engineRunning && !engineWasRunning_)
    {
        currentDrive_ = {};
        currentDriveActive_ = true;
    }

    if (sample.engineRunning)
    {
        accumulate(currentDrive_, elapsedMs, sample);
        accumulate(tripA_, elapsedMs, sample);
        accumulate(tripB_, elapsedMs, sample);
    }
    else if (engineWasRunning_)
    {
        currentDriveActive_ = false;
    }

    engineWasRunning_ = sample.engineRunning;
}

void TripComputer::resetTripA()
{
    tripA_ = {};
}

void TripComputer::restoreTripA(const TripAccumulator& saved)
{
    tripA_ = saved;
}

void TripComputer::resetTripB() { tripB_ = {}; }
void TripComputer::restoreTripB(const TripAccumulator& saved) { tripB_ = saved; }

double TripComputer::averageEconomyLPer100Km(const TripAccumulator& trip)
{
    if (trip.distanceKm < kMinimumEconomyDistanceKm)
    {
        return -1.0;
    }
    return trip.fuelUsedL * 100.0 / trip.distanceKm;
}

double TripComputer::averageSpeedKph(const TripAccumulator& trip)
{
    if (trip.movingMs == 0)
    {
        return -1.0;
    }
    return trip.distanceKm * 3600000.0 / static_cast<double>(trip.movingMs);
}

void TripComputer::accumulate(TripAccumulator& trip, const uint32_t elapsedMs, const TripSample& sample)
{
    trip.elapsedMs += elapsedMs;

    if (sample.speedValid)
    {
        const float speedKph = std::max(sample.speedKph, 0.0f);
        trip.distanceKm += static_cast<double>(speedKph) * elapsedMs / 3600000.0;
        if (speedKph >= kMovingThresholdKph)
        {
            trip.movingMs += elapsedMs;
        }
    }

    if (sample.fuelRateValid)
    {
        const float fuelRateLph = std::max(sample.fuelRateLph, 0.0f);
        trip.fuelUsedL += static_cast<double>(fuelRateLph) * elapsedMs / 3600000.0;
    }

    updatePeak(trip.maxBoostKpa, trip.hasBoost, sample.boostValid, sample.boostKpa);
    updatePeak(trip.maxEgt12C, trip.hasEgt12, sample.egt12Valid, sample.egt12C);
    updatePeak(trip.maxEgt13C, trip.hasEgt13, sample.egt13Valid, sample.egt13C);
    updatePeak(trip.maxCoolantC, trip.hasCoolant, sample.coolantValid, sample.coolantC);
    updatePeak(trip.maxRailPressureMpa, trip.hasRailPressure, sample.railPressureValid, sample.railPressureMpa);
}
