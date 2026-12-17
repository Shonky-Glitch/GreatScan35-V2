#pragma once
#include <cstdint>
#include <cmath>

namespace FuelCalibration {
// Raw trip accumulators stay unchanged. Apply this factor when presenting fuel
// volume/economy, so changing calibration also corrects existing trip totals.
struct State {
    float factor=1.0f,rawSinceFullL=0,lastActualL=0;
    uint8_t tracking=0,incomplete=0,reserved[2]={};
};
static_assert(sizeof(State)==16,"Fuel calibration storage/wire layout");
inline bool valid(const State& s) {
    return std::isfinite(s.factor) && s.factor>=0.5f && s.factor<=2.0f &&
        std::isfinite(s.rawSinceFullL) && s.rawSinceFullL>=0 && s.rawSinceFullL<=10000 &&
        std::isfinite(s.lastActualL) && s.lastActualL>=0 && s.lastActualL<=200 &&
        s.tracking<=1 && s.incomplete<=1 && !s.reserved[0] && !s.reserved[1];
}
enum class Result : uint8_t { Applied,NotStarted,TooLittleFuel,MissingData,InvalidAmount,OutsideRange };
inline const char* message(Result result) {
    switch(result) {
        case Result::Applied:return "Calibration saved / new full tank started";
        case Result::NotStarted:return "Start at a full tank first";
        case Result::TooLittleFuel:return "Use at least 5 L before calibrating";
        case Result::MissingData:return "Fuel data was missing / start again at full";
        case Result::InvalidAmount:return "Enter actual pump litres between 5 and 200 L";
        default:return "Correction outside 0.5-2.0x / check full-to-full fill";
    }
}
class Meter {
    State state_;
    double rawSinceFull_=0;
    uint32_t missingMs_=0;
public:
    const State& state() const {return state_;}
    bool restore(const State& state) {if(!valid(state)) return false;state_=state;rawSinceFull_=state.rawSinceFullL;missingMs_=0;return true;}
    double corrected(double raw) const {return raw*state_.factor;}
    void beginFull() {rawSinceFull_=0;state_.rawSinceFullL=0;state_.tracking=1;state_.incomplete=0;missingMs_=0;}
    void reset() {state_=State{};rawSinceFull_=0;missingMs_=0;}
    void invalidate() {if(state_.tracking) state_.incomplete=1;}
    void record(double rawIncrement,bool running,bool fuelKnown,uint32_t elapsedMs) {
        if(!state_.tracking) return;
        if(running && !fuelKnown) {
            const uint32_t step=elapsedMs>1000?1000:elapsedMs;
            if(missingMs_<5000) missingMs_+=step;
            if(missingMs_>=5000) state_.incomplete=1;
        } else missingMs_=0;
        if(std::isfinite(rawIncrement) && rawIncrement>=0 && rawIncrement<1) {
            rawSinceFull_+=rawIncrement;state_.rawSinceFullL=float(rawSinceFull_);
        }
        else state_.incomplete=1;
    }
    Result apply(float actualLitres) {
        if(!std::isfinite(actualLitres) || actualLitres<5 || actualLitres>200) return Result::InvalidAmount;
        if(!state_.tracking) return Result::NotStarted;
        if(state_.incomplete) return Result::MissingData;
        if(state_.rawSinceFullL<5) return Result::TooLittleFuel;
        const float factor=actualLitres/state_.rawSinceFullL;
        if(!std::isfinite(factor) || factor<0.5f || factor>2.0f) return Result::OutsideRange;
        state_.factor=factor;state_.lastActualL=actualLitres;beginFull();return Result::Applied;
    }
};
}
