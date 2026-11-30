#pragma once
#include "dsp/wav_generator.hpp"
#include "model/waveform_peaks.hpp"
#include "model/clip_arrangement.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class ContainerWav;

// Frames [offset, offset + length) of a WAV file, played from start on (all in frames).
// Trimming only moves those bounds; the file is untouched.
struct ArrangedWavClip : Clip {
    std::shared_ptr<const WavClip> wav;
    std::shared_ptr<const WaveformPeaks> peaks;

    // What it plays: nothing while its file is missing.
    int64_t frames() const;
    int64_t end() const { return start + frames(); }

    bool load(const std::string& json);
    void save(std::string& out);

};


