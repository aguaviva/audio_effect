#pragma once

#include "model/midi_clip_arrangement.hpp"

namespace midi_clip_clipboard {

void copy(const ArrangedMidiClip& clip);
const ArrangedMidiClip* get();

} // namespace midi_clip_clipboard
