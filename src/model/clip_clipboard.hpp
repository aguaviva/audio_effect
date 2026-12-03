#pragma once

#include "model/clip_arrangement.hpp"

// The one clip copied with Ctrl+C or Copy in a clip lane, shared by every lane editor. It
// holds a copy of either kind; an editor pastes it only into an arrangement that holds() it.
namespace clip_clipboard {

void copy(const Clip& clip);
// The copied clip, or nullptr before anything is copied.
const Clip* get();

} // namespace clip_clipboard
