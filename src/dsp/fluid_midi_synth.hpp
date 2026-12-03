#pragma once

#include "dsp/midi_synth.hpp"

#include <string>

struct _fluid_hashtable_t;
struct _fluid_synth_t;

// A MidiSynth played by FluidSynth from a SoundFont (.sf2), its programs taken from the
// SoundFont's first bank. Reverb and chorus are off; each lane's effects belong in the graph.
class FluidMidiSynth : public MidiSynth {
public:
    // Loads the SoundFont, on the UI thread; on failure error says why and the synth is silent.
    FluidMidiSynth(const std::string& soundfont_path, float sample_rate, std::string& error);
    ~FluidMidiSynth() override;
    FluidMidiSynth(const FluidMidiSynth&) = delete;
    FluidMidiSynth& operator=(const FluidMidiSynth&) = delete;

    void reset() override;
    void program_change(int channel, int program) override;
    void note_on(int channel, int pitch, int velocity) override;
    void note_off(int channel, int pitch) override;
    void render(float* left, float* right, size_t frames) override;

private:
    _fluid_hashtable_t* settings_ = nullptr;
    _fluid_synth_t* synth_ = nullptr;
    int soundfont_id_ = -1;
};
