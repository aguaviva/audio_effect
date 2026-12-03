#include "song_piano_roll.hpp"

#include "dsp/transport.hpp"
#include "model/tempo_grid.hpp"
#include "ui/piano_roll.hpp"

void render_song_piano_roll(audio_effect::PianoRollEditor& roll) {
    const TempoGrid& grid = song_grid();
    roll.SetTimeSignature(grid.numerator(), grid.denominator());
    roll.SetTempoMap(grid.tempo_map());
    roll.SetGridDivision(grid.division());
    roll.SetPlayheadSeconds(static_cast<float>(transport().seconds()));
    roll.Render("##piano_roll", ImVec2(0.0f, 0.0f));
    float seconds = 0.0f;
    if (roll.Seeked(&seconds)) {
        transport().seek_seconds(seconds);
    }
}
