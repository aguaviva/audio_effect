#include "multi_midi_generator.hpp"

#include "dsp/fluid_midi_synth.hpp"
#include "dsp/module_json.hpp"
#include "imgui.h"
#include "model/tempo_grid.hpp"
#include "ui/message_box.hpp"

#include <algorithm>
#include <cstring>
#include <memory>
#include <utility>

namespace {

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

// The MIDI channel playing program in a lane's synth, giving it the next free one the first
// time; programs[c] is the program on channel c, or -1. Past the 15 melodic channels, programs
// share them.
int midi_channel_for(std::vector<int>& programs, int program, int& used_channels) {
    for (int c = 0; c < MidiClipSchedule::kMidiChannels; ++c) {
        if (programs[static_cast<size_t>(c)] == program) {
            return c;
        }
    }
    constexpr int kMelodic = MidiClipSchedule::kMidiChannels - 1;
    const int slot = used_channels++ % kMelodic;
    const int c = slot < MidiClipSchedule::kPercussionChannel ? slot : slot + 1;
    programs[static_cast<size_t>(c)] = program;
    return c;
}

} // namespace

MultiMidiGenerator::MultiMidiGenerator() { sync(); }

bool MultiMidiGenerator::rebuild_rack() {
    if (soundfont_path_.empty()) {
        error_.clear();
        player_.publish_rack(nullptr);
        return true;
    }
    std::vector<std::unique_ptr<MidiSynth>> synths;
    for (int channel = 0; channel < arrangement_.channel_count(); ++channel) {
        std::string error;
        auto synth = std::make_unique<FluidMidiSynth>(soundfont_path_,
                                                      static_cast<float>(kSampleRate), error);
        if (!error.empty()) {
            error_ = std::move(error);
            return false;
        }
        synths.push_back(std::move(synth));
    }
    player_.publish_rack(std::make_unique<MidiSynthRack>(std::move(synths)));
    error_.clear();
    return true;
}

void MultiMidiGenerator::channel_count_changed() {
    if (!soundfont_path_.empty()) {
        rebuild_rack();
    }
}

bool MultiMidiGenerator::set_soundfont(const std::string& path) {
    std::string previous = std::move(soundfont_path_);
    soundfont_path_ = path;
    if (!rebuild_rack()) {
        soundfont_path_ = std::move(previous);
        return false;
    }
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
    schedule.programs.resize(static_cast<size_t>(arrangement_.channel_count()));
    schedule.spans.resize(static_cast<size_t>(arrangement_.channel_count()));
    schedule.events.resize(static_cast<size_t>(arrangement_.channel_count()));
    for (int channel = 0; channel < arrangement_.channel_count(); ++channel) {
        auto& programs = schedule.programs[static_cast<size_t>(channel)];
        auto& spans = schedule.spans[static_cast<size_t>(channel)];
        auto& events = schedule.events[static_cast<size_t>(channel)];
        programs.assign(MidiClipSchedule::kMidiChannels, -1);
        int used_channels = 0;
        for (int index = 0; index < arrangement_.clip_count(channel); ++index) {
            const ArrangedMidiClip& clip = arrangement_.clip(channel, index);
            const int midi_channel = midi_channel_for(programs, clip.program, used_channels);
            const int64_t clip_source_end = clip.offset + clip.length;
            for (const MidiClipNote& note : clip.notes) {
                const int64_t source_start = std::max(note.start, clip.offset);
                const int64_t source_end = std::min(note.start + note.duration, clip_source_end);
                if (source_start >= source_end) {
                    continue;
                }
                const double start = ticks_to_beats(clip.timeline_tick(source_start));
                const double end = ticks_to_beats(clip.timeline_tick(source_end));
                spans.push_back({start, end, note.pitch, note.velocity, midi_channel});
                events.push_back({start, note.pitch, note.velocity, true, midi_channel});
                events.push_back({end, note.pitch, 0, false, midi_channel});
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
    editor_.close_piano_rolls();
    update_outputs();
    // A SoundFont that does not load keeps its path, so saving again does not lose it.
    soundfont_path_.clear();
    module_json::read(json, "soundfont_path", soundfont_path_);
    if (!rebuild_rack()) {
        player_.publish_rack(nullptr);
    }
    sync();
    return true;
}

bool MultiMidiGenerator::render() {
    player_.collect();
    bool changed = render_channel_controls();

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

void MultiMidiGenerator::draw_windows(int node_id) { editor_.render_window(arrangement_, node_id); }

const char* MultiMidiGenerator::timeline_help() const {
    return "Copy a track from a MIDI node, then paste it here. Drag clips to arrange them or "
           "between channels; drag their edges to trim. Ctrl+C / X / V / D copy, cut, paste and "
           "duplicate; Delete removes. Double-click a clip to edit its notes. Clips follow the "
           "shared project tempo.";
}

void MultiMidiGenerator::draw_lanes(Timeline& timeline) { editor_.draw(timeline, arrangement_); }

void MultiMidiGenerator::play(float* const* outputs, int output_count, int64_t frame,
                              size_t frames) {
    player_.render(outputs, output_count, frame, frames);
}
