#pragma once

#include "model/clip_arrangement_midi.hpp"

namespace clip_clipboard_midi {

void copy(const ArrangedMidiClip& clip);
const ArrangedMidiClip* get();

} // namespace clip_clipboard_midi
