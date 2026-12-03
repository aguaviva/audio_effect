#include "clip_arrangement_midi.hpp"

#include "dsp/module_json.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace {

constexpr const char* kPrefix = "channel"; // "channelN_program", "channelN_clips"

} // namespace

bool MidiClipNote::load(const std::string& json) {
    int pitch_value = pitch;
    int velocity_value = velocity;
    float start_beat = 0.0f;
    float duration_beats = 1.0f;
    if (!module_json::read(json, "pitch", pitch_value) ||
        !module_json::read(json, "velocity", velocity_value) ||
        !module_json::read(json, "start", start_beat) ||
        !module_json::read(json, "duration", duration_beats)) {
        return false;
    }
    if (pitch_value < 0 || pitch_value > 127 || velocity_value < 1 || velocity_value > 127 ||
        !std::isfinite(start_beat) || !std::isfinite(duration_beats) || start_beat < 0.0f) {
        return false;
    }
    const int64_t duration_ticks = beats_to_ticks(duration_beats);
    if (duration_ticks <= 0) {
        return false;
    }
    pitch = pitch_value;
    velocity = velocity_value;
    start = beats_to_ticks(start_beat);
    duration = duration_ticks;
    return true;
}

void MidiClipNote::save(std::string& out) const {
    std::string item = "{";
    module_json::write_int(item, "pitch", pitch);
    module_json::write_int(item, "velocity", velocity);
    module_json::write_float(item, "start", static_cast<float>(ticks_to_beats(start)));
    module_json::write_float(item, "duration", static_cast<float>(ticks_to_beats(duration)));
    module_json::append_comma(out);
    out += item + '}';
}

std::unique_ptr<Clip> ArrangedMidiClip::clone() const {
    return std::make_unique<ArrangedMidiClip>(*this);
}

int64_t ArrangedMidiClip::source_end() const {
    int64_t end = offset + length;
    for (const MidiClipNote& note : notes) {
        end = std::max(end, note.start + note.duration);
    }
    return end;
}

bool ArrangedMidiClip::load(const std::string& json) {
    float start_beat = 0.0f;
    float offset_beats = 0.0f;
    float length_beats = 1.0f;
    program = -1;
    const bool ok = module_json::for_each_member(
        json, [&](const std::string& key, const std::string& text, size_t& i) {
            if (key == "label") {
                return module_json::parse_value(text, i, label);
            }
            if (key == "program") {
                return module_json::parse_value(text, i, program) && program >= 0 &&
                       program <= 127;
            }
            if (key == "start") {
                return module_json::parse_value(text, i, start_beat);
            }
            if (key == "offset") {
                return module_json::parse_value(text, i, offset_beats);
            }
            if (key == "length") {
                return module_json::parse_value(text, i, length_beats);
            }
            if (key == "notes") {
                return module_json::for_each_element(text, i, [&](const std::string& element) {
                    MidiClipNote note;
                    if (!note.load(element)) {
                        return false;
                    }
                    notes.push_back(note);
                    return true;
                });
            }
            return module_json::skip_value(text, i);
        });
    if (!ok || !std::isfinite(start_beat) || !std::isfinite(offset_beats) ||
        !std::isfinite(length_beats) || start_beat < 0.0f || offset_beats < 0.0f) {
        return false;
    }
    start = beats_to_ticks(start_beat);
    offset = beats_to_ticks(offset_beats);
    length = beats_to_ticks(length_beats);
    return length >= kMinimumLength;
}

void ArrangedMidiClip::save(std::string& out) const {
    std::string json = "{";
    module_json::write_string(json, "label", label);
    module_json::write_int(json, "program", program);
    module_json::write_float(json, "start", static_cast<float>(ticks_to_beats(start)));
    module_json::write_float(json, "offset", static_cast<float>(ticks_to_beats(offset)));
    module_json::write_float(json, "length", static_cast<float>(ticks_to_beats(length)));
    module_json::append_comma(json);
    json += "\"notes\":[";
    for (const MidiClipNote& note : notes) {
        note.save(json);
    }
    json += "]}";
    module_json::append_comma(out);
    out += json;
}

int MidiClipArrangement::add(int channel, ArrangedMidiClip clip) {
    return add_clip(channel, std::make_unique<ArrangedMidiClip>(std::move(clip)));
}

bool MidiClipArrangement::holds(const Clip& clip) const {
    return dynamic_cast<const ArrangedMidiClip*>(&clip) != nullptr;
}

std::unique_ptr<Clip> MidiClipArrangement::make_clip() const {
    return std::make_unique<ArrangedMidiClip>();
}

void MidiClipArrangement::set_program(int channel, int index, int program) {
    ArrangedMidiClip& clip = static_cast<ArrangedMidiClip&>(clip_at(channel, index));
    program = std::clamp(program, 0, 127);
    if (clip.program != program) {
        clip.program = program;
        ++revision_;
    }
}

void MidiClipArrangement::edit_note(int channel, int index, MidiClipNote note, bool insert) {
    ArrangedMidiClip& clip = static_cast<ArrangedMidiClip&>(clip_at(channel, index));
    if (insert) {
        note.start = std::max<int64_t>(note.start, 0);
        note.duration = std::max(note.duration, kMinimumLength);
        clip.notes.push_back(note);
        if (note.start + note.duration > clip.offset + clip.length) {
            clip.length = note.start + note.duration - clip.offset;
        }
        ++revision_;
        return;
    }

    const auto found = std::find_if(
        clip.notes.begin(), clip.notes.end(), [&](const MidiClipNote& existing) {
            return existing.pitch == note.pitch && existing.velocity == note.velocity &&
                   existing.start == note.start && existing.duration == note.duration;
        });
    if (found != clip.notes.end()) {
        clip.notes.erase(found);
        ++revision_;
    }
}

std::string MidiClipArrangement::save() const {
    std::string out = "{";
    module_json::write_int(out, "channels", channel_count());
    for (int channel = 0; channel < channel_count(); ++channel) {
        save_clips(out, kPrefix, channel);
    }
    out += '}';
    return out;
}

bool MidiClipArrangement::load(const std::string& json) {
    int channels = channel_count();
    module_json::read(json, "channels", channels);
    channels = std::clamp(channels, 1, kMaxChannels);
    channels_.clear();
    channels_.resize(static_cast<size_t>(channels));
    std::vector<int> channel_programs(static_cast<size_t>(channels), 0);
    const bool ok = module_json::for_each_member(
        json, [&](const std::string& key, const std::string& text, size_t& i) {
            for (int channel = 0; channel < channel_count(); ++channel) {
                if (key == channel_key(kPrefix, channel, "program")) {
                    int& program = channel_programs[static_cast<size_t>(channel)];
                    return module_json::parse_value(text, i, program) && program >= 0 &&
                           program <= 127;
                }
                if (key == channel_key(kPrefix, channel, "clips")) {
                    return load_clips(text, i, channel);
                }
            }
            return module_json::skip_value(text, i);
        });
    for (int channel = 0; channel < channel_count(); ++channel) {
        for (const std::unique_ptr<Clip>& c : channels_[channel]) {
            ArrangedMidiClip& clip = static_cast<ArrangedMidiClip&>(*c);
            if (clip.program < 0) {
                clip.program = channel_programs[static_cast<size_t>(channel)];
            }
        }
    }
    ++revision_;
    return ok;
}
