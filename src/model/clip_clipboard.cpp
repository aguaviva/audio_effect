#include "clip_clipboard.hpp"

namespace clip_clipboard {
namespace {

std::unique_ptr<Clip>& copied() {
    static std::unique_ptr<Clip> clip;
    return clip;
}

} // namespace

void copy(const Clip& clip) { copied() = clip.clone(); }

const Clip* get() { return copied().get(); }

} // namespace clip_clipboard
