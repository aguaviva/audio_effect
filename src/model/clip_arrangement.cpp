#include "clip_arrangement.hpp"
#include "dsp/module_json.hpp"

bool Clip::load(const std::string& json)
{
    float start = 0.0f;
    float offset = 0.0f;
    float length = 1.0f;
    const bool ok = module_json::for_each_member(json, [&](const std::string& key, const std::string& text, size_t& i) {
        if (key == "label") {
            return module_json::parse_value(text, i, label);
        }
        if (key == "start") {
            return module_json::parse_value(text, i, start);
        }
        if (key == "offset") {
            return module_json::parse_value(text, i, offset);
        }
        if (key == "length") {
            return module_json::parse_value(text, i, length);
        }
    });
    
    return true;
}


void Clip::save(std::string& out)
{
    std::string clip = "{";
    module_json::write_string(clip, "path", label);
    module_json::write_int(clip, "start", static_cast<int>(start));
    module_json::write_int(clip, "offset", static_cast<int>(offset));
    module_json::write_int(clip, "length", static_cast<int>(length));
    out += clip + '}';
}

ClipArrangement::ClipArrangement(int channels) : channels_(std::max(channels, 1)) 
{}


ClipArrangement::ClipArrangement(int channels)
    : channels_(static_cast<size_t>(std::clamp(channels, 1, kMaxChannels))) {}

void ClipArrangement::set_channel_count(int channels) {
    channels = std::clamp(channels, 1, kMaxChannels);
    if (channels != channel_count()) {
        channels_.resize(static_cast<size_t>(channels));
        ++revision_;
    }
}

void ClipArrangement::set_program(int channel, int program) {
    program = std::clamp(program, 0, 127);
    if (channels_[channel].program != program) {
        channels_[channel].program = program;
        ++revision_;
    }
}

int ClipArrangement::add(int channel, Clip *clip) {
    clip->start = std::max<int64_t>(clip->start, 0.0);
    clip->offset = std::max<int64_t>(clip->offset, 0.0);
    clip->length = std::max<int64_t>(clip->length, kMinimumLength);
    channels_[channel].clips.push_back(std::move(clip));
    ++revision_;
    return static_cast<int>(channels_[channel].clips.size()) - 1;
}

void ClipArrangement::edit_note(int channel, int index, MidiClipNote note, bool insert) {
    ArrangedMidiClip& clip = channels_[channel].clips[index];
    if (insert) {
        note.start = std::max(note.start, 0.0);
        note.duration = std::max(note.duration, kMinimumLength);
        clip.notes.push_back(note);
        const double source_end = clip.offset + clip.length;
        if (note.start + note.duration > source_end) {
            clip.length = note.start + note.duration - clip.offset;
        }
        ++revision_;
        return;
    }

    const auto found = std::find_if(
        clip.notes.begin(), clip.notes.end(), [&](const MidiClipNote& existing) {
            return existing.pitch == note.pitch && existing.velocity == note.velocity &&
                   std::abs(existing.start - note.start) < 1e-5 &&
                   std::abs(existing.duration - note.duration) < 1e-5;
        });
    if (found != clip.notes.end()) {
        clip.notes.erase(found);
        ++revision_;
    }
}

void ClipArrangement::move(int channel, int index, int64_t start) {
    Clip *clip = channels_[channel].clips[index];
    start = std::max<int64_t>(start, 0.0);
    if (clip->start != start) {
        clip->start = start;
        ++revision_;
    }
}

int ClipArrangement::move_to_channel(int channel, int index, int destination, double start) {
    if (channel == destination) {
        move(channel, index, start);
        return index;
    }
    Clip *clip = std::move(channels_[channel].clips[index]);
    clip->start = std::max(start, 0.0);
    auto& source = channels_[channel].clips;
    source.erase(source.begin() + index);
    auto& target = channels_[destination].clips;
    target.push_back(std::move(clip));
    ++revision_;
    return static_cast<int>(target.size()) - 1;
}

void ClipArrangement::trim_start(int channel, int index, int64_t start) {
    Clip *clip = channels_[channel].clips[index];
    const double end = clip->end();
    start = std::clamp(start, std::max<int64_t>(0.0, clip->start - clip->offset),
                       end - kMinimumLength);
    if (start != clip->start) {
        clip->offset += start - clip->start;
        clip->length = end - start;
        clip->start = start;
        ++revision_;
    }
}

void ClipArrangement::trim_end(int channel, int index, int64_t end) {
    Clip *clip = channels_[channel].clips[index];
    int64_t source_end = clip->offset + clip->length;
    for (const MidiClipNote& note : clip->notes) {
        source_end = std::max<int64_t>(source_end, note.start + note.duration);
    }
    const int64_t limit = clip->start + std::max(kMinimumLength, source_end - clip->offset);
    end = std::clamp(end, clip->start + kMinimumLength, limit);
    if (end != clip->end()) {
        clip->length = end - clip->start;
        ++revision_;
    }
}

void ClipArrangement::remove(int channel, int index) {
    auto& clips = channels_[channel].clips;
    clips.erase(clips.begin() + index);
    ++revision_;
}

int ClipArrangement::duplicate(int channel, int index) {
    Clip *copy = channels_[channel].clips[index];
    copy->start = copy->end();
    return add(channel, std::move(copy));
}

void ClipArrangement::clear() {
    channels_.assign(channels_.size(), Channel{});
    ++revision_;
}