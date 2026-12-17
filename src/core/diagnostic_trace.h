#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

// Bounded RAM capture; overwrites are counted and exposed in every export.
class DiagnosticTrace
{
public:
    static constexpr size_t Capacity = 512;
    enum class Direction : uint8_t { Rx, Tx, TxFailed };
    struct Frame {
        uint32_t sequence = 0, uptimeMs = 0, id = 0;
        uint8_t bus = 0, length = 0;
        Direction direction = Direction::Rx;
        uint8_t data[8] = {};
    };
    void start(uint32_t nowMs) { count_ = head_ = 0; total_ = 0; startedMs_ = nowMs; ++generation_; active_ = true; }
    void stop() { active_ = false; }
    bool active() const { return active_; }
    size_t size() const { return count_; }
    uint32_t dropped() const { return total_ - static_cast<uint32_t>(count_); }
    uint32_t generation() const { return generation_; }
    uint32_t startedMs() const { return startedMs_; }
    const Frame& at(size_t index) const { return frames_[(head_ + Capacity - count_ + index) % Capacity]; }
    void add(uint32_t nowMs, uint8_t bus, Direction direction, uint32_t id, const uint8_t* data, size_t length) {
        if (!active_ || !data || length > 8) return;
        auto& frame = frames_[head_];
        frame = {};
        frame.sequence = total_++;
        frame.uptimeMs = nowMs;
        frame.bus = bus;
        frame.direction = direction;
        frame.id = id;
        frame.length = static_cast<uint8_t>(length);
        std::memcpy(frame.data, data, length);
        head_ = (head_ + 1) % Capacity;
        if (count_ < Capacity) ++count_;
    }
private:
    Frame frames_[Capacity] = {};
    size_t count_ = 0, head_ = 0;
    uint32_t total_ = 0, generation_ = 0, startedMs_ = 0;
    bool active_ = false;
};
