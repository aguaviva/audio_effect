#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct MidiClipNote {
    int pitch = 60;
    double start = 0.0;
    double duration = 1.0;
    int velocity = 100;
};

struct ArrangedMidiClip {
    std::string label;
    double start = 0.0;
    double offset = 0.0;
    double length = 1.0;
    std::vector<MidiClipNote> notes;

    double timeline_beat(double source_beat) const { return start + source_beat - offset; }
    double source_beat(double timeline_beat) const { return timeline_beat - start + offset; }
    double end() const { return start + length; }
};

class MidiClipArrangement {
public:
    static constexpr int kDefaultChannels = 4;
    static constexpr int kMaxChannels = 16;
    static constexpr double kMinimumLength = 1.0 / 64.0;

    explicit MidiClipArrangement(int channels = kDefaultChannels);

    int channel_count() const { return static_cast<int>(channels_.size()); }
    void set_channel_count(int channels);
    int program(int channel) const { return channels_[channel].program; }
    void set_program(int channel, int program);
    const std::vector<ArrangedMidiClip>& clips(int channel) const {
        return channels_[channel].clips;
    }

    int add(int channel, ArrangedMidiClip clip);
    void edit_note(int channel, int index, MidiClipNote note, bool insert);
    void move(int channel, int index, double start);
    int move_to_channel(int channel, int index, int destination, double start);
    void trim_start(int channel, int index, double start);
    void trim_end(int channel, int index, double end);
    void remove(int channel, int index);
    int duplicate(int channel, int index);
    void clear();

    uint64_t revision() const { return revision_; }
    std::string save() const;
    bool load(const std::string& json);

private:
    struct Channel {
        int program = 0;
        std::vector<ArrangedMidiClip> clips;
    };

    std::vector<Channel> channels_;
    uint64_t revision_ = 0;
};
