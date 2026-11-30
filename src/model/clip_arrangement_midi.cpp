#include "clip_arrangement_midi.hpp"

#include "dsp/module_json.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace {

bool read_clip(const std::string& json, ArrangedMidiClip& clip) {
    float start = 0.0f;
    float offset = 0.0f;
    float length = 1.0f;
    const bool ok = module_json::for_each_member(
        json, [&](const std::string& key, const std::string& text, size_t& i) {
            if (key == "label") {
                return module_json::parse_value(text, i, clip.label);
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
            if (key == "notes") {
                return module_json::for_each_element(
                    text, i, [&](const std::string& element) {
                        MidiClipNote note;
                        int pitch = note.pitch;
                        int velocity = note.velocity;
                        float note_start = 0.0f;
                        float duration = 1.0f;
                        if (!module_json::read(element, "pitch", pitch) ||
                            !module_json::read(element, "velocity", velocity) ||
                            !module_json::read(element, "start", note_start) ||
                            !module_json::read(element, "duration", duration)) {
                            return false;
                        }
                        if (pitch < 0 || pitch > 127 || velocity < 1 || velocity > 127 ||
                            !(duration > 0.0f) || note_start < 0.0f ||
                            !std::isfinite(note_start) || !std::isfinite(duration)) {
                            return false;
                        }
                        note.pitch = pitch;
                        note.velocity = velocity;
                        note.start = note_start;
                        note.duration = duration;
                        clip.notes.push_back(note);
                        return true;
                    });
            }
            return module_json::skip_value(text, i);
        });
    if (!ok || !(length >= MidiClipArrangement::kMinimumLength) ||
        !std::isfinite(start) || !std::isfinite(offset) || !std::isfinite(length) ||
        start < 0.0f || offset < 0.0f) {
        return false;
    }
    clip.start = start;
    clip.offset = offset;
    clip.length = length;
    return true;
}

void write_clip(std::string& out, const ArrangedMidiClip& clip) {
    std::string json = "{";
    module_json::write_string(json, "label", clip.label);
    module_json::write_float(json, "start", static_cast<float>(clip.start));
    module_json::write_float(json, "offset", static_cast<float>(clip.offset));
    module_json::write_float(json, "length", static_cast<float>(clip.length));
    module_json::append_comma(json);
    json += "\"notes\":[";
    for (const MidiClipNote& note : clip.notes) {
        std::string item = "{";
        module_json::write_int(item, "pitch", note.pitch);
        module_json::write_int(item, "velocity", note.velocity);
        module_json::write_float(item, "start", static_cast<float>(note.start));
        module_json::write_float(item, "duration", static_cast<float>(note.duration));
        module_json::append_comma(json);
        json += item + '}';
    }
    json += "]}";
    module_json::append_comma(out);
    out += json;
}

std::string channel_key(int channel, const char* field) {
    return "channel" + std::to_string(channel + 1) + "_" + field;
}

} // namespace



std::string MidiClipArrangement::save() const {
    std::string out = "{";
    module_json::write_int(out, "channels", channel_count());
    for (int channel = 0; channel < channel_count(); ++channel) {
        module_json::append_comma(out);
        out += '"' + channel_key(channel, "program") + "\":";
        out += std::to_string(channels_[channel].program);
        module_json::append_comma(out);
        out += '"' + channel_key(channel, "clips") + "\":[";
        for (const ArrangedMidiClip& clip : channels_[channel].clips) {
            write_clip(out, clip);
        }
        out += ']';
    }
    out += '}';
    return out;
}

bool MidiClipArrangement::load(const std::string& json) {
    int channels = channel_count();
    module_json::read(json, "channels", channels);
    channels = std::clamp(channels, 1, kMaxChannels);
    channels_.assign(static_cast<size_t>(channels), Channel{});
    const bool ok = module_json::for_each_member(
        json, [&](const std::string& key, const std::string& text, size_t& i) {
            for (int channel = 0; channel < channel_count(); ++channel) {
                if (key == channel_key(channel, "program")) {
                    int program = 0;
                    if (!module_json::parse_value(text, i, program) ||
                        program < 0 || program > 127) {
                        return false;
                    }
                    channels_[channel].program = program;
                    return true;
                }
                if (key == channel_key(channel, "clips")) {
                    return module_json::for_each_element(
                        text, i, [&](const std::string& element) {
                            ArrangedMidiClip clip;
                            if (!read_clip(element, clip)) {
                                return false;
                            }
                            channels_[channel].clips.push_back(std::move(clip));
                            return true;
                        });
                }
            }
            return module_json::skip_value(text, i);
        });
    ++revision_;
    return ok;
}
