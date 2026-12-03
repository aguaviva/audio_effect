#pragma once

#include "dsp/midi_synth.hpp"
#include "dsp/rt_handoff.hpp"
#include "model/clip_arrangement_midi.hpp"
#include "model/tempo_grid.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct MidiClipSchedule {
    static constexpr int kMidiChannels = MidiSynth::kChannels;
    static constexpr int kPercussionChannel = 9; // General MIDI drums; never given a program

    uint64_t generation = 0;
    struct NoteSpan {
        double start = 0.0;
        double end = 0.0;
        int pitch = 60;
        int velocity = 100;
        int midi_channel = 0;
    };
    struct Event {
        double beat = 0.0;
        int pitch = 60;
        int velocity = 100;
        bool note_on = false;
        int midi_channel = 0;
    };

    TempoGrid grid;
    // Per lane, the program on each of its synth's MIDI channels, or -1 where unused.
    std::vector<std::vector<int>> programs;
    std::vector<std::vector<NoteSpan>> spans;
    std::vector<std::vector<Event>> events;
};

// The synths of a Multi MIDI node, one per lane, built on the UI thread and handed to the
// player whole; any MidiSynth will do.
class MidiSynthRack {
public:
    explicit MidiSynthRack(std::vector<std::unique_ptr<MidiSynth>> synths);

    int channel_count() const;

private:
    friend class MidiClipPlayer;

    struct Voice {
        std::unique_ptr<MidiSynth> synth;
        std::array<std::array<unsigned, 128>, MidiClipSchedule::kMidiChannels> active_notes{};
        std::vector<float> left = std::vector<float>(4096);
        std::vector<float> right = std::vector<float>(4096);
    };

    std::vector<Voice> voices_;
    uint64_t generation_ = 0;
};

// UI publishes immutable clip schedules and pre-built synth racks. The audio thread owns
// and mutates the synths; replaced objects are collected on the UI thread.
class MidiClipPlayer {
public:
    void publish_schedule(MidiClipSchedule schedule);
    void publish_rack(std::unique_ptr<MidiSynthRack> rack);
    void collect();
    void render(float* const* outputs, int output_count, int64_t frame, size_t frames);

private:
    void reset_voice(MidiSynthRack::Voice& voice, const MidiClipSchedule& schedule,
                     size_t channel, double beat);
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
