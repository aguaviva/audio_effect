#pragma once

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include "model/clip_arrangement.hpp"

// MIDI clips and notes are placed in ticks, so edits are exact; imported files are rescaled into
// this resolution, which every common file resolution divides. Saved patches keep beats.
constexpr int64_t kTicksPerBeat = 960;

inline double ticks_to_beats(int64_t ticks) {
    return static_cast<double>(ticks) / static_cast<double>(kTicksPerBeat);
}

inline int64_t beats_to_ticks(double beats) {
    return std::llround(beats * static_cast<double>(kTicksPerBeat));
}

// One note of a MIDI clip, timed from the start of the clip's source (not the song), so it
// stays put inside the clip however the clip is moved or trimmed.
struct MidiClipNote {
    int pitch = 60;                   // MIDI note number
    int64_t start = 0;                // ticks into the clip's source
    int64_t duration = kTicksPerBeat; // ticks
    int velocity = 100;

    bool load(const std::string& json);
    void save(std::string& out) const;
};

// A MIDI clip: a block in a Multi MIDI lane that plays a list of notes with one General MIDI
// instrument. It is what the user creates with "New MIDI Track", pastes after copying a track
// from a MIDI Generator, and opens in a piano roll by double-clicking.
//
// Its notes are its source (see Clip): they are timed from the start of the source, and the
// clip plays the ones within [offset, offset + length), cut at those bounds, starting at start
// on the song's timeline. Everything is in ticks (kTicksPerBeat to a beat).
//
// Each clip has its own instrument (program), so one lane can hold, say, a piano clip and then
// a strings clip; the player gives every instrument in a lane its own MIDI channel.
struct ArrangedMidiClip : Clip {
    static constexpr int64_t kMinimumLength = kTicksPerBeat / 64;

    std::vector<MidiClipNote> notes;
    int program = 0; // General MIDI instrument, 0-127

    ArrangedMidiClip() { length = kTicksPerBeat; }

    // Between a tick of its source and a tick of the song's timeline.
    int64_t timeline_tick(int64_t source_tick) const { return start + source_tick - offset; }
    int64_t source_tick(int64_t timeline_tick) const { return timeline_tick - start + offset; }

    std::unique_ptr<Clip> clone() const override;
    int64_t minimum_length() const override { return kMinimumLength; }
    // The end of its last note, if past the clip's end.
    int64_t source_end() const override;
    // program is -1 when json has none, as in patches from when it belonged to the channel.
    bool load(const std::string& json) override;
    void save(std::string& out) const override;
};

// The song of a Multi MIDI node: its lanes of ArrangedMidiClips (see ClipArrangement). Besides
// the shared edits, it changes a clip's instrument and its notes (for the piano roll), and
// saves to and loads from the node's JSON in the patch.
class MidiClipArrangement : public ClipArrangement {
public:
    static constexpr int64_t kMinimumLength = ArrangedMidiClip::kMinimumLength;

    using ClipArrangement::ClipArrangement;

    const ArrangedMidiClip& clip(int channel, int index) const {
        return static_cast<const ArrangedMidiClip&>(ClipArrangement::clip(channel, index));
    }
    // Appends clip to the channel, clamped to valid bounds; its index.
    int add(int channel, ArrangedMidiClip clip);
    bool holds(const Clip& clip) const override;
    void set_program(int channel, int index, int program);
    // Inserts note, growing the clip to hold it, or removes the note equal to it.
    void edit_note(int channel, int index, MidiClipNote note, bool insert);

    // The whole arrangement as a JSON object, times in beats.
    std::string save() const;
    // Replaces the arrangement with json's; also reads patches from before clips had their own
    // instrument, giving each clip its channel's.
    bool load(const std::string& json);

protected:
    std::unique_ptr<Clip> make_clip() const override;
};
