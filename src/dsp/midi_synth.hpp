#pragma once

#include <cstddef>

// A multi-timbral software synthesizer that plays MIDI: 16 channels, each with its own
// program (General MIDI numbering, 0-127), rendering stereo. MidiClipPlayer drives one per
// lane of a Multi MIDI node through this interface, so the synth behind it (FluidMidiSynth,
// or any other) can be swapped without touching the player.
//
// Audio thread only once handed to the player: no method may allocate or block.
class MidiSynth {
public:
    static constexpr int kChannels = 16;

    virtual ~MidiSynth() = default;

    // Silences every note and returns every channel to its default program.
    virtual void reset() = 0;
    virtual void program_change(int channel, int program) = 0;
    virtual void note_on(int channel, int pitch, int velocity) = 0;
    virtual void note_off(int channel, int pitch) = 0;
    // Writes the next frames of sound, one sample per frame into each of left and right.
    virtual void render(float* left, float* right, size_t frames) = 0;
};
