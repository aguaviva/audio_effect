#include "clip_arrangement.hpp"

#include "dsp/module_json.hpp"

#include <algorithm>
#include <utility>

ClipArrangement::ClipArrangement(int channels)
    : channels_(static_cast<size_t>(std::clamp(channels, 1, kMaxChannels))) {}

ClipArrangement::ClipArrangement(const ClipArrangement& other) { *this = other; }

ClipArrangement& ClipArrangement::operator=(const ClipArrangement& other) {
    if (this == &other) {
        return *this;
    }
    channels_.clear();
    channels_.resize(other.channels_.size());
    for (size_t ch = 0; ch < other.channels_.size(); ++ch) {
        for (const std::unique_ptr<Clip>& clip : other.channels_[ch]) {
            channels_[ch].push_back(clip->clone());
        }
    }
    ++revision_;
    return *this;
}

void ClipArrangement::set_channel_count(int channels) {
    channels = std::clamp(channels, 1, kMaxChannels);
    if (channels != channel_count()) {
        channels_.resize(static_cast<size_t>(channels));
        ++revision_;
    }
}

int ClipArrangement::add_clip(int channel, std::unique_ptr<Clip> clip) {
    clip->start = std::max<int64_t>(clip->start, 0);
    clip->offset = std::max<int64_t>(clip->offset, 0);
    // A negative length is a WAV clip's "to the end of the file".
    if (clip->length >= 0) {
        clip->length = std::max(clip->length, clip->minimum_length());
    }
    channels_[channel].push_back(std::move(clip));
    ++revision_;
    return clip_count(channel) - 1;
}

int ClipArrangement::add_copy(int channel, const Clip& clip, int64_t start) {
    std::unique_ptr<Clip> copy = clip.clone();
    copy->start = start;
    return add_clip(channel, std::move(copy));
}

void ClipArrangement::move(int channel, int index, int64_t start) {
    Clip& clip = clip_at(channel, index);
    start = std::max<int64_t>(start, 0);
    if (clip.start != start) {
        clip.start = start;
        ++revision_;
    }
}

int ClipArrangement::move_to_channel(int channel, int index, int destination, int64_t start) {
    if (channel == destination) {
        move(channel, index, start);
        return index;
    }
    auto& source = channels_[channel];
    std::unique_ptr<Clip> clip = std::move(source[index]);
    source.erase(source.begin() + index);
    clip->start = std::max<int64_t>(start, 0);
    channels_[destination].push_back(std::move(clip));
    ++revision_;
    return clip_count(destination) - 1;
}

void ClipArrangement::trim_start(int channel, int index, int64_t start) {
    Clip& clip = clip_at(channel, index);
    const int64_t minimum = clip.minimum_length();
    const int64_t end = clip.end();
    if (end - clip.start < minimum) {
        return;
    }
    start = std::clamp(start, std::max<int64_t>(0, clip.start - clip.offset), end - minimum);
    if (start != clip.start) {
        clip.offset += start - clip.start;
        clip.length = end - start;
        clip.start = start;
        ++revision_;
    }
}

void ClipArrangement::trim_end(int channel, int index, int64_t end) {
    Clip& clip = clip_at(channel, index);
    const int64_t minimum = clip.minimum_length();
    if (clip.end() - clip.start < minimum) {
        return;
    }
    const int64_t limit = clip.start + std::max(minimum, clip.source_end() - clip.offset);
    end = std::clamp(end, clip.start + minimum, limit);
    if (end != clip.end()) {
        clip.length = end - clip.start;
        ++revision_;
    }
}

void ClipArrangement::remove(int channel, int index) {
    auto& clips = channels_[channel];
    clips.erase(clips.begin() + index);
    ++revision_;
}

int ClipArrangement::duplicate(int channel, int index) {
    std::unique_ptr<Clip> copy = clip(channel, index).clone();
    copy->start = copy->end();
    return add_clip(channel, std::move(copy));
}

void ClipArrangement::clear() {
    for (auto& clips : channels_) {
        clips.clear();
    }
    ++revision_;
}

std::string ClipArrangement::channel_key(const char* prefix, int channel, const char* field) {
    return prefix + std::to_string(channel + 1) + "_" + field;
}

void ClipArrangement::save_clips(std::string& out, const char* prefix, int channel) const {
    if (channels_[channel].empty()) {
        return;
    }
    module_json::append_comma(out);
    out += '"' + channel_key(prefix, channel, "clips") + "\":[";
    for (const std::unique_ptr<Clip>& clip : channels_[channel]) {
        clip->save(out);
    }
    out += ']';
}

bool ClipArrangement::load_clips(const std::string& text, size_t& i, int channel) {
    return module_json::for_each_element(text, i, [&](const std::string& element) {
        std::unique_ptr<Clip> clip = make_clip();
        if (!clip->load(element)) {
            return false;
        }
        channels_[channel].push_back(std::move(clip));
        return true;
    });
}
