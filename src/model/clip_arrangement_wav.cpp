#include "clip_arrangement_wav.hpp"

#include "dsp/module_json.hpp"
#include "model/container_wav.hpp"

#include <algorithm>
#include <cstring>

namespace {

int64_t file_frames(const WavClip& wav) {
    return static_cast<int64_t>(wav.interleaved_stereo.size() / 2);
}

const char* leaf_of(const std::string& path) {
    const char* slash = std::strrchr(path.c_str(), '/');
    return slash ? slash + 1 : path.c_str();
}

} // namespace

int64_t ArrangedWavClip::frames() const {
    if (!wav) {
        return 0;
    }
    const int64_t available = std::max<int64_t>(0, file_frames(*wav) - offset);
    return length < 0 ? available : std::min(length, available);
}

std::unique_ptr<Clip> ArrangedWavClip::clone() const {
    return std::make_unique<ArrangedWavClip>(*this);
}

int64_t ArrangedWavClip::source_end() const { return wav ? file_frames(*wav) : 0; }

bool ArrangedWavClip::load(const std::string& json) {
    int start_frame = 0;
    int offset_frame = 0;
    int length_frames = -1;
    module_json::read(json, "path", label);
    module_json::read(json, "start", start_frame);
    module_json::read(json, "offset", offset_frame);
    module_json::read(json, "length", length_frames);
    start = start_frame;
    offset = offset_frame;
    length = length_frames < 0 ? -1 : std::max(length_frames, 1);
    return true;
}

void ArrangedWavClip::save(std::string& out) const {
    std::string clip = "{";
    module_json::write_string(clip, "path", label);
    module_json::write_int(clip, "start", static_cast<int>(start));
    module_json::write_int(clip, "offset", static_cast<int>(offset));
    if (length >= 0) {
        module_json::write_int(clip, "length", static_cast<int>(length));
    }
    module_json::append_comma(out);
    out += clip + '}';
}

int WavClipArrangement::add(int channel, ArrangedWavClip clip) {
    return add_clip(channel, std::make_unique<ArrangedWavClip>(std::move(clip)));
}

bool WavClipArrangement::holds(const Clip& clip) const {
    return dynamic_cast<const ArrangedWavClip*>(&clip) != nullptr;
}

std::unique_ptr<Clip> WavClipArrangement::make_clip() const {
    return std::make_unique<ArrangedWavClip>();
}

void WavClipArrangement::save_members(std::string& out, const char* prefix) const {
    for (int ch = 0; ch < channel_count(); ++ch) {
        save_clips(out, prefix, ch);
    }
}

void WavClipArrangement::load_members(const std::string& json, const char* prefix,
                                      ContainerWav& library) {
    clear();
    module_json::for_each_member(json, [&](const std::string& key, const std::string& text,
                                           size_t& i) {
        for (int ch = 0; ch < channel_count(); ++ch) {
            if (key == channel_key(prefix, ch, "clips")) {
                return load_clips(text, i, ch);
            }
        }
        return module_json::skip_value(text, i);
    });
    for (auto& clips : channels_) {
        clips.erase(std::remove_if(clips.begin(), clips.end(),
                                   [](const std::unique_ptr<Clip>& c) { return c->label.empty(); }),
                    clips.end());
        for (const std::unique_ptr<Clip>& c : clips) {
            ArrangedWavClip& clip = static_cast<ArrangedWavClip&>(*c);
            clip.start = std::max<int64_t>(clip.start, 0);
            clip.offset = std::max<int64_t>(clip.offset, 0);
            const ContainerWav::Entry& file = library.get(clip.label);
            clip.wav = file.wav;
            clip.peaks = file.peaks;
            if (!file.wav) {
                clip.error = leaf_of(clip.label) + std::string(": ") + file.error;
            }
        }
    }
    ++revision_;
}
