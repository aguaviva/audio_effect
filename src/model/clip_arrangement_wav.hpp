#pragma once
#include "dsp/wav_generator.hpp"
#include "model/waveform_peaks.hpp"
#include "model/clip_arrangement.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class ContainerWav;

// A WAV clip: a block in a Multi WAV lane that plays part of a WAV file. The user adds one by
// loading a file into a lane, and can then move, trim, copy and duplicate it.
//
// The file is its source (see Clip): it plays frames [offset, offset + length) of the file at
// label, starting at start on the song's timeline, all in frames. The decoded file and its
// waveform peaks (for drawing) are shared with every other clip of the same file, through
// ContainerWav. When the file can't be found the clip stays, silent and with its error set, so
// saving the patch again does not lose it.
struct ArrangedWavClip : Clip {
    static constexpr int64_t kMinimumLength = 1;

    std::shared_ptr<const WavClip> wav;
    std::shared_ptr<const WaveformPeaks> peaks;
    std::string error; // why wav is null; not saved

    ArrangedWavClip() { length = -1; } // to the end of the file

    // What it plays: nothing while its file is missing.
    int64_t frames() const;

    std::unique_ptr<Clip> clone() const override;
    int64_t minimum_length() const override { return kMinimumLength; }
    int64_t end() const override { return start + frames(); }
    // The file's length, or 0 while it is missing.
    int64_t source_end() const override;
    // Only the path and bounds; the file is attached by WavClipArrangement::load_members.
    bool load(const std::string& json) override;
    void save(std::string& out) const override;
};

// The song of a Multi WAV node: its lanes of ArrangedWavClips (see ClipArrangement), saved in
// and loaded from the node's JSON in the patch.
class WavClipArrangement : public ClipArrangement {
public:
    using ClipArrangement::ClipArrangement;

    const ArrangedWavClip& clip(int channel, int index) const {
        return static_cast<const ArrangedWavClip&>(ClipArrangement::clip(channel, index));
    }
    // Appends clip to the channel, clamped to valid bounds; its index.
    int add(int channel, ArrangedWavClip clip);
    bool holds(const Clip& clip) const override;

    // "<prefix>N_clips":[...] members for each channel with clips, appended to an object.
    void save_members(std::string& out, const char* prefix) const;
    // Reads those members; a clip whose file is missing is kept, with its error set, so saving
    // again does not lose it. Leaves channels not in json empty.
    void load_members(const std::string& json, const char* prefix, ContainerWav& library);

protected:
    std::unique_ptr<Clip> make_clip() const override;
};
