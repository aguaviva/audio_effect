#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct Clip {

    std::string label;
    int64_t start = 0.0;
    int64_t offset = 0.0;
    int64_t length = 1.0;

    int64_t timeline_beat(int64_t source_beat) const { return start + source_beat - offset; }
    int64_t source_beat(int64_t timeline_beat) const { return timeline_beat - start + offset; }
    int64_t end() const { return start + length; }

    bool load(const std::string& json);
    void save(std::string& out);
};

struct ClipArrangement
{
    ClipArrangement(int channels);
    int channel_count() const { return static_cast<int>(channels_.size()); }
    void set_channel_count(int channels);
    int program(int channel) const { return channels_[channel].program; }
    void set_program(int channel, int program);
    const std::vector<Clip *>& clips(int channel) const {
        return channels_[channel]->clips;
    }

    int add(int channel, Clip *clip);
    //void edit_note(int channel, int index, MidiClipNote note, bool insert);
    void move(int channel, int index, int64_t start);
    int move_to_channel(int channel, int index, int destination, int64_t start);
    void trim_start(int channel, int index, int64_t start);
    void trim_end(int channel, int index, int64_t end);
    void remove(int channel, int index);
    int duplicate(int channel, int index);
    void clear();

    uint64_t revision() const { return revision_; }

    bool load(const std::string& json);
    void save(std::string& out);

private:
    struct Channel {
        int program = 0;
        std::vector<Clip *> clips;
    };

    std::vector<Channel> channels_;
    uint64_t revision_ = 0;    

    int kDefaultChannels = 4;
    int kMaxChannels = 16;
    //double kMinimumLength = 1.0 / 64.0;

};
