#include "fluid_midi_synth.hpp"

#include <fluidsynth.h>

#include <algorithm>
#include <cstring>

FluidMidiSynth::FluidMidiSynth(const std::string& soundfont_path, float sample_rate,
                               std::string& error) {
    settings_ = new_fluid_settings();
    if (!settings_) {
        error = "FluidSynth could not create settings.";
        return;
    }
    if (fluid_settings_setnum(settings_, "synth.sample-rate", sample_rate) != FLUID_OK ||
        fluid_settings_setnum(settings_, "synth.gain", 0.6) != FLUID_OK ||
        fluid_settings_setint(settings_, "synth.reverb.active", 0) != FLUID_OK ||
        fluid_settings_setint(settings_, "synth.chorus.active", 0) != FLUID_OK) {
        error = "FluidSynth rejected its audio settings.";
        return;
    }
    synth_ = new_fluid_synth(settings_);
    if (!synth_) {
        error = "FluidSynth could not create a synthesizer.";
        return;
    }
    soundfont_id_ = fluid_synth_sfload(synth_, soundfont_path.c_str(), 1);
    if (soundfont_id_ < 0) {
        error = "FluidSynth could not load the SoundFont.";
    }
}

FluidMidiSynth::~FluidMidiSynth() {
    if (synth_) {
        delete_fluid_synth(synth_);
    }
    if (settings_) {
        delete_fluid_settings(settings_);
    }
}

void FluidMidiSynth::reset() {
    if (synth_) {
        fluid_synth_system_reset(synth_);
    }
}

void FluidMidiSynth::program_change(int channel, int program) {
    if (synth_ && soundfont_id_ >= 0) {
        fluid_synth_program_select(synth_, channel, soundfont_id_, 0, std::clamp(program, 0, 127));
    }
}

void FluidMidiSynth::note_on(int channel, int pitch, int velocity) {
    if (synth_) {
        fluid_synth_noteon(synth_, channel, pitch, velocity);
    }
}

void FluidMidiSynth::note_off(int channel, int pitch) {
    if (synth_) {
        fluid_synth_noteoff(synth_, channel, pitch);
    }
}

void FluidMidiSynth::render(float* left, float* right, size_t frames) {
    if (!synth_) {
        std::memset(left, 0, frames * sizeof(float));
        std::memset(right, 0, frames * sizeof(float));
        return;
    }
    fluid_synth_write_float(synth_, static_cast<int>(frames), left, 0, 1, right, 0, 1);
}
