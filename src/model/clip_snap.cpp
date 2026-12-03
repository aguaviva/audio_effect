#include "clip_snap.hpp"

#include "model/clip_arrangement.hpp"
#include "model/clip_timebase.hpp"
#include "model/tempo_grid.hpp"

#include <algorithm>
#include <cmath>

int64_t ClipSnap::edge(int64_t position, int channel, int index) const {
    const double seconds = timebase.seconds_at(position);
    int64_t snapped = timebase.position_at(grid.snap_seconds(seconds));
    double best = std::abs(timebase.seconds_at(snapped) - seconds);
    for (int ch = 0; ch < arrangement.channel_count(); ++ch) {
        for (int i = 0; i < arrangement.clip_count(ch); ++i) {
            const Clip& c = arrangement.clip(ch, i);
            if ((ch == channel && i == index) || c.end() <= c.start) {
                continue;
            }
            for (int64_t e : {c.start, c.end()}) {
                const double distance = std::abs(timebase.seconds_at(e) - seconds);
                if (distance <= tolerance && distance < best) {
                    best = distance;
                    snapped = e;
                }
            }
        }
    }
    return std::max<int64_t>(snapped, 0);
}

int64_t ClipSnap::start(int64_t start, int64_t length, int channel, int index) const {
    const int64_t by_start = edge(start, channel, index);
    const int64_t by_end = edge(start + length, channel, index) - length;
    const double seconds = timebase.seconds_at(start);
    if (by_end >= 0 && std::abs(timebase.seconds_at(by_end) - seconds) <
                           std::abs(timebase.seconds_at(by_start) - seconds)) {
        return by_end;
    }
    return by_start;
}
