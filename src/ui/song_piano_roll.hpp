#pragma once

namespace audio_effect {
class PianoRollEditor;
}

// Renders roll, filling the window, in step with the song: the song grid's time signature,
// tempo map and snap division, and the transport's playhead. Pressing the roll's ruler seeks
// the transport. For the piano roll windows of the MIDI nodes.
void render_song_piano_roll(audio_effect::PianoRollEditor& roll);
