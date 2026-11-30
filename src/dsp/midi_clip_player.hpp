#pragma once

#include "dsp/rt_handoff.hpp"
#include "model/clip_arrangement_midi.hpp"
#include "model/tempo_grid.hpp"

#include <fluidsynth.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct MidiClipSchedule {
    uint64_t generation = 0;
    struct NoteSpan {
        double start = 0.0;
        double end = 0.0;
        int pitch = 60;
        int velocity = 100;
    };
    struct Event {
        double beat = 0.0;
        int pitch = 60;
        int velocity = 100;
        bool note_on = false;
    };

    TempoGrid grid;
    std::vector<int> programs;
    std::vector<std::vector<NoteSpan>> spans;
    std::vector<std::vector<Event>> events;
};

class MidiSynthRack {
public:
    MidiSynthRack(const std::string& soundfont_path, int channels, float sample_rate,
                  std::string& error);
    ~MidiSynthRack();
    MidiSynthRack(const MidiSynthRack&) = delete;
    MidiSynthRack& operator=(const MidiSynthRack&) = delete;

    int channel_count() const;

private:
    friend class MidiClipPlayer;

    struct Voice {
        fluid_settings_t* settings = nullptr;
        fluid_synth_t* synth = nullptr;
        int soundfont_id = -1;
        std::array<unsigned, 128> active_notes{};
        std::vector<float> left = std::vector<float>(4096);
        std::vector<float> right = std::vector<float>(4096);
    };

    std::vector<Voice> voices_;
    uint64_t generation_ = 0;
};

// UI publishes immutable clip schedules and pre-built FluidSynth racks. The audio thread owns
// and mutates the synths; replaced objects are collected on the UI thread.
class MidiClipPlayer {
public:
    void publish_schedule(MidiClipSchedule schedule);
    void publish_rack(std::unique_ptr<MidiSynthRack> rack);
    void collect();
    void render(float* const* outputs, int output_count, int64_t frame, size_t frames);

private:
    void reset_voice(MidiSynthRack::Voice& voice, int program,
                     const MidiClipSchedule& schedule, size_t channel, double beat);
    void render_voice(MidiSynthRack::Voice& voice, float* output, size_t offset,
                      size_t frames);

    RtHandoff<const MidiClipSchedule> schedule_handoff_;
    RtHandoff<MidiSynthRack> rack_handoff_;
    uint64_t next_schedule_generation_ = 0;
    uint64_t next_rack_generation_ = 0;
    uint64_t active_schedule_generation_ = 0;
    uint64_t active_rack_generation_ = 0;
    int64_t next_frame_ = -1;
};
