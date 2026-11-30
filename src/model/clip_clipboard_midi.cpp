#include "clip_clipboard_midi.hpp"

#include <optional>

namespace clip_clipboard_midi {
namespace {

std::optional<ArrangedMidiClip>& copied() {
    static std::optional<ArrangedMidiClip> clip;
    return clip;
}

} // namespace

void copy(const ArrangedMidiClip& clip) { copied() = clip; }

const ArrangedMidiClip* get() { return copied() ? &*copied() : nullptr; }

} // namespace clip_clipboard_midi
