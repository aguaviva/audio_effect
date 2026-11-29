#include "midi_clip_clipboard.hpp"

#include <optional>

namespace midi_clip_clipboard {
namespace {

std::optional<ArrangedMidiClip>& copied() {
    static std::optional<ArrangedMidiClip> clip;
    return clip;
}

} // namespace

void copy(const ArrangedMidiClip& clip) { copied() = clip; }

const ArrangedMidiClip* get() { return copied() ? &*copied() : nullptr; }

} // namespace midi_clip_clipboard
