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


void ArrangedWavClip::save(std::string& out, const char* prefix) const {
    for (int ch = 0; ch < channel_count(); ++ch) {
        if (channels_[ch].clips.empty()) {
            continue;
        }
        module_json::append_comma(out);
        out += '"' + channel_key(prefix, ch, "clips") + "\":[";
        for (const ArrangedWavClip& c : channels_[ch].clips) {
            module_json::append_comma(out);
            std::string clip = "{";
            module_json::write_string(clip, "path", c.label);
            module_json::write_int(clip, "start", static_cast<int>(c.start));
            module_json::write_int(clip, "offset", static_cast<int>(c.offset));
            if (c.length >= 0) {
                module_json::write_int(clip, "length", static_cast<int>(c.length));
            }
            out += clip + '}';
        }
        out += ']';
    }
}

void WavClipArrangement::load(const std::string& json, const char* prefix,
                                   ContainerWav& library) {
    clear();
    module_json::for_each_member(json, [&](const std::string& key, const std::string& text,
                                           size_t& i) {
        for (int ch = 0; ch < channel_count(); ++ch) {
            if (key != channel_key(prefix, ch, "clips")) {
                continue;
            }
            return module_json::for_each_element(text, i, [&](const std::string& element) {
                ArrangedWavClip clip;
                int start = 0;
                int offset = 0;
                int length = -1;
                module_json::read(element, "path", clip.label);
                module_json::read(element, "start", start);
                module_json::read(element, "offset", offset);
                module_json::read(element, "length", length);
                if (clip.label.empty()) {
                    return true;
                }
                clip.start = start;
                clip.offset = offset;
                clip.length = length < 0 ? -1 : std::max(length, 1);
                const ContainerWav::Entry& file = library.get(clip.label);
                clip.wav = file.wav;
                clip.peaks = file.peaks;
                if (!file.wav) {
                    set_error(ch, leaf_of(clip.label) + std::string(": ") + file.error);
                }
                add(ch, std::move(clip));
                return true;
            });
        }
        return module_json::skip_value(text, i);
    });
}
