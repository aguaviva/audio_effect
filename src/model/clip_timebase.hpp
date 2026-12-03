#pragma once

#include "model/clip_arrangement_midi.hpp"
#include "model/tempo_grid.hpp"

#include <cmath>
#include <cstdint>

// Converts an arrangement's positions to seconds and back, so edits can be measured on screen.
class ClipTimebase {
public:
    virtual ~ClipTimebase() = default;
    virtual double seconds_at(int64_t position) const = 0;
    virtual int64_t position_at(double seconds) const = 0;
};

// Positions in frames.
class FrameTimebase : public ClipTimebase {
public:
    explicit FrameTimebase(uint32_t sample_rate) : sample_rate_(sample_rate) {}
    double seconds_at(int64_t frame) const override {
        return static_cast<double>(frame) / sample_rate_;
    }
    int64_t position_at(double seconds) const override {
        return std::llround(seconds * sample_rate_);
    }

private:
    uint32_t sample_rate_;
};

// Positions in MIDI ticks, through the grid's tempo changes.
class TickTimebase : public ClipTimebase {
public:
    explicit TickTimebase(const TempoGrid& grid) : grid_(grid) {}
    double seconds_at(int64_t tick) const override {
        return grid_.seconds_at_beat(ticks_to_beats(tick));
    }
    int64_t position_at(double seconds) const override {
        return beats_to_ticks(grid_.beat_at_seconds(seconds));
    }

private:
    const TempoGrid& grid_;
};
