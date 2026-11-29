#include "multi_midi_generator.hpp"

#include "dsp/module_json.hpp"
#include "dsp/transport.hpp"
#include "imgui.h"
#include "model/tempo_grid.hpp"
#include "ui/message_box.hpp"
#include "ui/timeline.hpp"
#include "ui/timeline_group.hpp"
#include "ui/transport_controls.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <utility>

namespace {

const char* const kChannelPins[] = {
    "ch 1", "ch 2", "ch 3", "ch 4", "ch 5", "ch 6", "ch 7", "ch 8",
    "ch 9", "ch 10", "ch 11", "ch 12", "ch 13", "ch 14", "ch 15", "ch 16"};
static_assert(std::size(kChannelPins) == MultiMidiGenerator::kMaxChannels,
              "one name per MIDI output");

bool same_grid(const TempoGrid& a, const TempoGrid& b) {
    if (a.numerator() != b.numerator() || a.denominator() != b.denominator() ||
        a.division() != b.division() || a.tempo_map().size() != b.tempo_map().size()) {
        return false;
    }
    for (size_t i = 0; i < a.tempo_map().size(); ++i) {
        if (a.tempo_map()[i].beat != b.tempo_map()[i].beat ||
            a.tempo_map()[i].seconds_per_beat != b.tempo_map()[i].seconds_per_beat) {
            return false;
        }
    }
    return true;
}

} // namespace

MultiMidiGenerator::MultiMidiGenerator()
    : arrangement_(kDefaultChannels), outputs_(arrangement_.channel_count()) {
    sync();
}

void MultiMidiGenerator::get_inputs(int* count, const char* const** str) const {
    *count = 0;
    *str = nullptr;
}

void MultiMidiGenerator::get_outputs(int* count, const char* const** str) const {
    *count = outputs_.load(std::memory_order_relaxed);
    *str = kChannelPins;
}

void MultiMidiGenerator::set_channel_count(int channels) {
    arrangement_.set_channel_count(std::clamp(channels, 1, kMaxChannels));
    outputs_.store(arrangement_.channel_count(), std::memory_order_relaxed);
    if (!soundfont_path_.empty()) {
        std::string error;
        auto rack = std::make_unique<MidiSynthRack>(soundfont_path_,
                                                    arrangement_.channel_count(),
                                                    static_cast<float>(kSampleRate), error);
        if (error.empty()) {
            player_.publish_rack(std::move(rack));
            error_.clear();
        } else {
            error_ = std::move(error);
        }
    }
    sync();
}

bool MultiMidiGenerator::set_soundfont(const std::string& path) {
    if (path.empty()) {
        soundfont_path_.clear();
        error_.clear();
        player_.publish_rack(nullptr);
        return true;
    }
    std::string error;
    auto rack = std::make_unique<MidiSynthRack>(path, arrangement_.channel_count(),
                                                static_cast<float>(kSampleRate), error);
    if (!error.empty()) {
        error_ = std::move(error);
        return false;
    }
    player_.publish_rack(std::move(rack));
    soundfont_path_ = path;
    error_.clear();
    return true;
}

void MultiMidiGenerator::sync() {
    player_.collect();
    const TempoGrid& grid = song_grid();
    if (arrangement_.revision() == synced_revision_ && has_synced_grid_ &&
        same_grid(synced_grid_, grid)) {
        return;
    }
    synced_revision_ = arrangement_.revision();
    synced_grid_ = grid;
    has_synced_grid_ = true;

    MidiClipSchedule schedule;
    schedule.grid = grid;
    schedule.programs.reserve(static_cast<size_t>(arrangement_.channel_count()));
    schedule.spans.resize(static_cast<size_t>(arrangement_.channel_count()));
    schedule.events.resize(static_cast<size_t>(arrangement_.channel_count()));
    for (int channel = 0; channel < arrangement_.channel_count(); ++channel) {
        schedule.programs.push_back(arrangement_.program(channel));
        auto& spans = schedule.spans[static_cast<size_t>(channel)];
        auto& events = schedule.events[static_cast<size_t>(channel)];
        for (const ArrangedMidiClip& clip : arrangement_.clips(channel)) {
            const double clip_source_end = clip.offset + clip.length;
            for (const MidiClipNote& note : clip.notes) {
                const double source_start = std::max(note.start, clip.offset);
                const double source_end = std::min(note.start + note.duration, clip_source_end);
                if (source_start >= source_end) {
                    continue;
                }
                const double start = clip.start + source_start - clip.offset;
                const double end = clip.start + source_end - clip.offset;
                spans.push_back({start, end, note.pitch, note.velocity});
                events.push_back({start, note.pitch, note.velocity, true});
                events.push_back({end, note.pitch, 0, false});
            }
        }
        std::stable_sort(events.begin(), events.end(),
                         [](const MidiClipSchedule::Event& a,
                            const MidiClipSchedule::Event& b) {
                             if (a.beat != b.beat) {
                                 return a.beat < b.beat;
                             }
                             return a.note_on < b.note_on;
                         });
    }
    player_.publish_schedule(std::move(schedule));
}

std::string MultiMidiGenerator::save() const {
    std::string out = "{";
    module_json::write_string(out, "soundfont_path", soundfont_path_);
    module_json::append_object_members(out, arrangement_.save());
    out += '}';
    return out;
}

bool MultiMidiGenerator::load(const std::string& json) {
    if (!arrangement_.load(json)) {
        return false;
    }
    editor_.close_piano_roll();
    outputs_.store(arrangement_.channel_count(), std::memory_order_relaxed);
    std::string path;
    module_json::read(json, "soundfont_path", path);
    soundfont_path_.clear();
    player_.publish_rack(nullptr);
    if (!path.empty()) {
        if (!set_soundfont(path)) {
            soundfont_path_ = path;
        }
    }
    sync();
    return true;
}

bool MultiMidiGenerator::render() {
    bool changed = false;
    player_.collect();
    transport_controls(true);

    int channels = arrangement_.channel_count();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Channels");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x));
    if (ImGui::InputInt("##channels", &channels)) {
        set_channel_count(channels);
        changed = true;
    }

    const std::string picked = soundfont_picker_.poll();
    if (!picked.empty()) {
        if (set_soundfont(picked)) {
            changed = true;
        } else {
            show_error("Could not load SoundFont " + picked + ":\n" + error_);
        }
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("SoundFont");
    ImGui::SameLine();
    if (ImGui::SmallButton(soundfont_path_.empty() ? "Choose..." : "Change...")) {
        soundfont_picker_.open(soundfont_path_);
    }
    if (soundfont_path_.empty()) {
        ImGui::TextDisabled("No SoundFont loaded");
    } else {
        const char* slash = std::strrchr(soundfont_path_.c_str(), '/');
        ImGui::TextDisabled("%s", slash ? slash + 1 : soundfont_path_.c_str());
    }
    if (!error_.empty()) {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x);
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.4f, 1.0f), "%s", error_.c_str());
        ImGui::PopTextWrapPos();
    }
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x);
    ImGui::TextDisabled("Copy a MIDI track, paste it into a channel, then double-click to edit notes.");
    ImGui::PopTextWrapPos();
    return changed;
}

void MultiMidiGenerator::render_window() {
    editor_.render_window(arrangement_);
    sync();
}

bool MultiMidiGenerator::render_timeline(Timeline& timeline, const char* title) {
    char note[48];
    std::snprintf(note, sizeof(note), "%d %s", arrangement_.channel_count(),
                  arrangement_.channel_count() == 1 ? "channel" : "channels");
    timeline_title_row(
        timeline, title,
        "Copy a track from a MIDI node, then paste it here. Drag clips to arrange them or "
        "between channels; drag their edges to trim. Ctrl+C / X / V / D copy, cut, paste and "
        "duplicate; Delete removes. Double-click a clip to edit its notes. Clips follow the "
        "shared project tempo.",
        note);
    editor_.draw(timeline, arrangement_);
    sync();
    return true;
}

void MultiMidiGenerator::process(const float* const* /*inputs*/, int /*input_count*/,
                                 size_t sample_count, float /*sample_rate*/) {
    std::array<float*, kMaxOutputs> outputs;
    for (int channel = 0; channel < kMaxOutputs; ++channel) {
        outputs[static_cast<size_t>(channel)] = output_buffer(channel);
    }
    if (!transport().block_playing()) {
        for (float* output : outputs) {
            if (output) {
                std::fill(output, output + sample_count, 0.0f);
            }
        }
        return;
    }
    player_.render(outputs.data(), kMaxOutputs, transport().block_frame(), sample_count / 2);
}
