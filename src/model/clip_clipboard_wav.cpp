#include "clip_clipboard_wav.hpp"

#include <optional>

namespace clip_clipboard {
namespace {

std::optional<ArrangedWavClip>& copied() {
    static std::optional<ArrangedWavClip> clip;
    return clip;
}

} // namespace

void copy(const ArrangedWavClip& clip) { copied() = clip; }

const ArrangedWavClip* get() { return copied() ? &*copied() : nullptr; }

} // namespace clip_clipboard
