#pragma once

#include "model/clip_arrangement_wav.hpp"

namespace clip_clipboard {

void copy(const ArrangedWavClip& clip);
const ArrangedWavClip* get();

} // namespace clip_clipboard
