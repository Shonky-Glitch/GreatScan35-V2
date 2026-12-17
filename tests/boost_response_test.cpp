#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>

#include "decoders.h"
#include "poll_scheduler.h"
#include "../include/project_config.h"

namespace
{
void pressureFreshness()
{
    LiveData data;
    const uint8_t map[] = {220}, baro[] = {100}, rpm[] = {0x1F, 0x40};
    assert(decodeMode01(0x0B, map, sizeof(map), 100, data));
    assert(std::fabs(data.boostKpa.value - 118.7f) < 0.01f);
    assert(data.boostKpa.updatedMs == 100);
    assert(decodeMode01(0x33, baro, sizeof(baro), 200, data));
    assert(data.boostKpa.value == 120 && data.boostKpa.updatedMs == 100);
    assert(decodeMode01(0x0C, rpm, sizeof(rpm), 2500, data));
    assert(data.boostKpa.updatedMs == 100);
    assert(!metricFresh(data.boostKpa, 2601, ProjectConfig::kLiveMetricStaleMs));
    assert(decodeMode01(0x33, baro, sizeof(baro), 2601, data));
    assert(!metricFresh(data.boostKpa, 2601, ProjectConfig::kLiveMetricStaleMs));

    // Falling pressure takes effect on the next MAP sample, without smoothing.
    const uint8_t idleMap[] = {98};
    assert(decodeMode01(0x0B, idleMap, sizeof(idleMap), 2700, data));
    assert(data.boostKpa.value == 0 && data.boostKpa.updatedMs == 2700);
    assert(!decodeMode01(0x0B, nullptr, 0, 2800, data));
    assert(data.boostKpa.updatedMs == 2700);

    const uint32_t beforeWrap = UINT32_MAX - 20;
    assert(decodeMode01(0x0B, map, sizeof(map), beforeWrap, data));
    assert(decodeMode01(0x33, baro, sizeof(baro), 10, data));
    assert(data.boostKpa.updatedMs == beforeWrap);
    assert(metricFresh(data.boostKpa, 10, ProjectConfig::kLiveMetricStaleMs));
    assert(!metricFresh(data.boostKpa, 2500, ProjectConfig::kLiveMetricStaleMs));
}

void scheduling()
{
    constexpr size_t count = 41, boost = 2;
    const auto priority = [](size_t index) { return index == boost; };
    PollScheduler scheduler;
    std::array<uint32_t, count> last{};
    std::array<unsigned, count> visits{};
    uint32_t previousBoost = 0, maxGap = 0;
    // A saturated background queue must not make boost wait a full circuit.
    for (uint32_t now = 1000; now < 11000; now += 20)
    {
        const size_t selected = scheduler.select(count, [&](size_t index) {
            return index != boost || PollScheduler::due(last[index], ProjectConfig::kBoostPollMs, now);
        }, priority);
        assert(selected < count);
        if (selected == boost)
        {
            if (previousBoost && now - previousBoost > maxGap) maxGap = now - previousBoost;
            previousBoost = now;
        }
        last[selected] = now;
        ++visits[selected];
        scheduler.dispatched(selected, count, priority(selected));
    }
    assert(visits[boost] == 100 && maxGap == ProjectConfig::kBoostPollMs);
    for (size_t i = 0; i < count; ++i) assert(visits[i] > 0);

    // When responses take longer than the fast period (including timeouts),
    // priority still leaves a background turn and retains its cursor.
    scheduler = PollScheduler{};
    size_t nextBackground = 0;
    for (unsigned turn = 0; turn < 100; ++turn)
    {
        const size_t selected = scheduler.select(count, [](size_t) { return true; }, priority);
        if (turn % 2 == 0) assert(selected == boost);
        else
        {
            if (nextBackground == boost) ++nextBackground;
            assert(selected == nextBackground);
            nextBackground = (nextBackground + 1) % count;
        }
        scheduler.dispatched(selected, count, priority(selected));
    }

    // Ineligible fast/session/bus work cannot interfere with ordinary order.
    scheduler = PollScheduler{};
    for (size_t next = 0; next < count; ++next)
    {
        if (next == boost) continue;
        const size_t selected = scheduler.select(count, [](size_t i) { return i != boost; }, priority);
        assert(selected == next);
        scheduler.dispatched(selected, count, false);
    }
    assert(scheduler.select(count, [](size_t) { return false; }, priority) == count);
    assert(scheduler.select(0, [](size_t) { return true; }, priority) == 0);
    assert(scheduler.select(count, [](size_t i) { return i == boost; }, priority) == boost);
    scheduler.dispatched(boost, count, true);
    assert(scheduler.select(count, [](size_t i) { return i == boost; }, priority) == boost);
    assert(PollScheduler::due(0, 100, 10));
    assert(!PollScheduler::due(100, 100, 199));
    assert(PollScheduler::due(100, 100, 200));
    assert(!PollScheduler::due(UINT32_MAX - 50, 100, 48));
    assert(PollScheduler::due(UINT32_MAX - 50, 100, 49));
    std::cout << "Boost scheduling: 100 ms maximum interval with 40 busy background polls; no starvation\n";
}
}

int main()
{
    pressureFreshness();
    scheduling();
    std::cout << "Boost response tests passed\n";
}
