#pragma once

#include <cstddef>
#include <cstdint>

// Prioritize a due fast reading without losing the background round-robin
// position. Even a slow/missing fast response must leave background work a turn.
class PollScheduler
{
public:
    static bool due(uint32_t lastRequestMs, uint32_t periodMs, uint32_t nowMs)
    {
        return lastRequestMs == 0 || static_cast<uint32_t>(nowMs - lastRequestMs) >= periodMs;
    }

    template<class Ready, class Priority>
    size_t select(size_t count, Ready ready, Priority priority) const
    {
        if (!count) return count;
        for (unsigned pass = 0; pass < 2; ++pass)
        {
            const bool wantPriority = pass == 0 ? !lastWasPriority_ : lastWasPriority_;
            for (size_t offset = 0; offset < count; ++offset)
            {
                const size_t index = (next_ + offset) % count;
                if (priority(index) == wantPriority && ready(index)) return index;
            }
        }
        return count;
    }

    void dispatched(size_t index, size_t count, bool priority)
    {
        lastWasPriority_ = priority;
        if (!priority && count) next_ = (index + 1) % count;
    }

private:
    size_t next_ = 0;
    bool lastWasPriority_ = false;
};
