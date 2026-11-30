#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "model/clip_arrangement.hpp"

struct MidiClipNote {
    int pitch = 60;
    double start = 0.0;
    double duration = 1.0;
    int velocity = 100;

    bool load(const std::string& json);
    void save(std::string& out);
};

struct ArrangedMidiClip : Clip {
    std::vector<MidiClipNote> notes;

    double timeline_beat(double source_beat) const { return start + source_beat - offset; }
    double source_beat(double timeline_beat) const { return timeline_beat - start + offset; }
    double end() const { return start + length; }

    bool load(const std::string& json);
    void save(std::string& out);

};


