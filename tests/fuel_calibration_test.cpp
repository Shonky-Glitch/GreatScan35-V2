#include "../src/core/fuel_calibration.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace FuelCalibration;
int main() {
    Meter meter;assert(valid(meter.state()) && meter.corrected(40)==40);
    assert(meter.apply(40)==Result::NotStarted);
    meter.beginFull();
    for(int i=0;i<60000;++i) meter.record(0.001,true,true,2);
    assert(std::abs(meter.state().rawSinceFullL-60)<0.001f);
    for(int i=0;i<100000;++i) meter.record(0.000001,true,true,2);
    assert(std::abs(meter.state().rawSinceFullL-60.1f)<0.0001f);
    assert(meter.apply(66.11f)==Result::Applied);
    assert(std::abs(meter.state().factor-1.1f)<0.0001f && meter.state().tracking && meter.state().rawSinceFullL==0);
    assert(std::abs(meter.corrected(40)-44)<0.001);
    for(int i=0;i<5000;++i) meter.record(0.01,true,true,1000);
    assert(meter.apply(52)==Result::Applied && std::abs(meter.state().factor-1.04f)<0.0001f);
    Meter restored;assert(restored.restore(meter.state()));assert(restored.state().factor==meter.state().factor);
    auto bad=meter.state();bad.factor=std::numeric_limits<float>::quiet_NaN();assert(!restored.restore(bad));
    for(int i=0;i<500;++i) restored.record(0.01,true,true,1000);
    for(int i=0;i<5;++i) restored.record(0,true,false,1000);
    assert(restored.apply(10)==Result::MissingData);
    restored.beginFull();for(int i=0;i<5;++i) restored.record(0,false,false,1000);
    assert(!restored.state().incomplete && restored.apply(10)==Result::TooLittleFuel);
    for(int i=0;i<1000;++i) restored.record(0.01,true,true,1000);
    assert(restored.apply(200)==Result::OutsideRange);
    assert(restored.apply(0)==Result::InvalidAmount);
    restored.invalidate();assert(restored.state().incomplete);
    restored.reset();assert(valid(restored.state()) && restored.state().factor==1 && !restored.state().tracking);
    puts("Fuel calibration tests passed: full-to-full correction, raw precision, independent totals, persistence validation, missing data and rejected amounts.");
}
