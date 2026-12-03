#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// The data behind the clips the Multi WAV and Multi MIDI nodes show in their timeline lanes,
// and that their players turn into sound.
//
// A clip is one block on a lane: a stretch of some source material (a WAV file, or a list of
// MIDI notes) placed at a point of the song. It plays the source from offset for length, and
// that starts sounding at start on the song's timeline:
//
//     source:    |-------[offset ........ offset + length)------|
//     timeline:          [start ......... start + length)
//
// Trimming a clip's left edge moves start and offset together; trimming its right edge
// changes length; moving it changes start. The source itself is never modified, so a trim can
// be undone by dragging the edge back.
//
// Positions are integers in the kind's own unit: sample frames for WAV clips, MIDI ticks for
// MIDI clips (see ClipTimebase for converting either to seconds). This base holds what both
// kinds share; ArrangedWavClip and ArrangedMidiClip add their source.
struct Clip {
    std::string label; // shown on the clip; a WAV clip's file path
    int64_t start = 0;  // where it begins on the timeline
    int64_t offset = 0; // where in its source it begins
    int64_t length = 1; // how much of the source it plays

    Clip() = default;
    Clip(const Clip&) = default;
    Clip& operator=(const Clip&) = default;
    virtual ~Clip() = default;

    virtual std::unique_ptr<Clip> clone() const = 0;
    // The shortest a trim leaves it.
    virtual int64_t minimum_length() const = 0;
    virtual int64_t end() const { return start + length; }
    // How far into its source trimming its end may reach.
    virtual int64_t source_end() const = 0;
    virtual bool load(const std::string& json) = 0;
    // Appends the clip as a JSON object.
    virtual void save(std::string& out) const = 0;
};

// The clips of one Multi WAV or Multi MIDI node: a few channels (the lanes in the timeline,
// each with its own output pin), each holding any number of clips, which mix where they
// overlap. It is the node's song: the lane editor (ClipLaneEditor) edits it, the node saves it
// in the patch, and whenever revision() changes the node rebuilds the schedule its audio-thread
// player reads.
//
// A clip is addressed by (channel, index), its index being its place among the channel's clips
// in the order they were added; later clips are drawn on top. Edits go through the methods
// below, which keep every clip within its source and at least its minimum length.
//
// UI thread only. This base handles the clips as Clip; WavClipArrangement and
// MidiClipArrangement each hold one kind and hand it out typed.
class ClipArrangement {
public:
    static constexpr int kDefaultChannels = 4;
    static constexpr int kMaxChannels = 16;

    explicit ClipArrangement(int channels = kDefaultChannels);
    ClipArrangement(const ClipArrangement& other);
    ClipArrangement& operator=(const ClipArrangement& other);
    virtual ~ClipArrangement() = default;

    int channel_count() const { return static_cast<int>(channels_.size()); }
    // Removing channels drops their clips.
    void set_channel_count(int channels);
    int clip_count(int channel) const { return static_cast<int>(channels_[channel].size()); }
    const Clip& clip(int channel, int index) const { return *channels_[channel][index]; }

    void move(int channel, int index, int64_t start);
    // Moves a clip to another channel at start; returns its index in the destination.
    int move_to_channel(int channel, int index, int destination, int64_t start);
    // Moves one edge, within the source and leaving at least the clip's minimum length.
    void trim_start(int channel, int index, int64_t start);
    void trim_end(int channel, int index, int64_t end);
    void remove(int channel, int index);
    // A copy straight after the clip; its index.
    int duplicate(int channel, int index);
    // Whether clip is of the kind this arrangement holds.
    virtual bool holds(const Clip& clip) const = 0;
    // Adds a copy of clip, which it holds(), at start on the channel; its index.
    int add_copy(int channel, const Clip& clip, int64_t start);
    // Empties every channel, keeping their count.
    void clear();

    // Changes on every edit, so owners know when to hand players a new copy.
    uint64_t revision() const { return revision_; }

    static std::string channel_key(const char* prefix, int channel, const char* field);

protected:
    // An empty clip of the kind this arrangement holds, for load_clips to fill.
    virtual std::unique_ptr<Clip> make_clip() const = 0;

    int add_clip(int channel, std::unique_ptr<Clip> clip);
    Clip& clip_at(int channel, int index) { return *channels_[channel][index]; }
    // "<prefix>N_clips":[...] appended to an object, unless the channel has no clips.
    void save_clips(std::string& out, const char* prefix, int channel) const;
    // Appends the clips of the JSON array at text[i] to the channel.
    bool load_clips(const std::string& text, size_t& i, int channel);

    std::vector<std::vector<std::unique_ptr<Clip>>> channels_;
    uint64_t revision_ = 0;
};
