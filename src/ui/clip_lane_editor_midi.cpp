#include "clip_lane_editor_midi.hpp"

#include "dsp/transport.hpp"
#include "imgui.h"
#include "model/general_midi_programs.hpp"
#include "ui/song_piano_roll.hpp"
#include "ui/timeline.hpp"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace {

MidiClipArrangement& midi(ClipArrangement& arrangement) {
    return static_cast<MidiClipArrangement&>(arrangement);
}

const MidiClipArrangement& midi(const ClipArrangement& arrangement) {
    return static_cast<const MidiClipArrangement&>(arrangement);
}

void draw_box(Timeline& timeline, const ClipTimebase& time, const ArrangedMidiClip& clip,
              int64_t start, bool selected, bool preview) {
    const double start_seconds = time.seconds_at(start);
    const double end_seconds = time.seconds_at(start + clip.length);
    timeline.ExtendTo(end_seconds);
    const ImVec2 lane_min = timeline.LaneMin();
    const ImVec2 lane_max = timeline.LaneMax();
    const float top = lane_min.y + 2.0f;
    const float bottom = lane_max.y - 2.0f;
    const float x0 = timeline.XAt(start_seconds);
    const float x1 = std::max(timeline.XAt(end_seconds), x0 + 1.0f);
    const ImU32 background = preview ? IM_COL32(90, 150, 210, 105)
                                    : (selected ? IM_COL32(70, 125, 185, 225)
                                                : IM_COL32(50, 95, 145, 210));
    const ImU32 note_color = preview ? IM_COL32(220, 235, 255, 135)
                                    : IM_COL32(190, 220, 255, 235);
    const ImU32 sounding_color = IM_COL32(255, 200, 60, 255);
    const int64_t playhead =
        preview ? -1 : time.position_at(transport().seconds());
    ImDrawList* draw = ImGui::GetWindowDrawList();
    timeline.PushLaneClip();
    draw->AddRectFilled(ImVec2(x0, top), ImVec2(x1, bottom), background, 3.0f);

    int low = 127;
    int high = 0;
    for (const MidiClipNote& note : clip.notes) {
        if (note.start < clip.offset + clip.length &&
            note.start + note.duration > clip.offset) {
            low = std::min(low, note.pitch);
            high = std::max(high, note.pitch);
        }
    }
    if (low <= high) {
        const int span = std::max(high - low + 1, 12);
        const int base = low - (span - (high - low + 1)) / 2;
        const float row = (bottom - top - 4.0f) / static_cast<float>(span);
        for (const MidiClipNote& note : clip.notes) {
            const int64_t note_start = std::max(note.start, clip.offset);
            const int64_t note_end = std::min(note.start + note.duration,
                                              clip.offset + clip.length);
            if (note_start >= note_end) {
                continue;
            }
            const int64_t placed_start = start + clip.timeline_tick(note_start) - clip.start;
            const int64_t placed_end = start + clip.timeline_tick(note_end) - clip.start;
            const float nx0 = timeline.XAt(time.seconds_at(placed_start));
            const float nx1 = std::max(timeline.XAt(time.seconds_at(placed_end)), nx0 + 1.0f);
            const float y = bottom - 2.0f -
                            static_cast<float>(note.pitch - base + 1) * row;
            const bool sounding = playhead >= placed_start && playhead < placed_end;
            draw->AddRectFilled(ImVec2(nx0, y), ImVec2(nx1, y + std::max(row - 1.0f, 1.0f)),
                                sounding ? sounding_color : note_color);
        }
    }
    if (x1 - x0 > 36.0f) {
        draw->AddText(ImVec2(x0 + 5.0f, top + 2.0f), IM_COL32(245, 248, 255, 255),
                      clip.label.c_str());
    }
    draw->AddRect(ImVec2(x0, top), ImVec2(x1, bottom),
                  selected ? IM_COL32(245, 248, 255, 255) : IM_COL32(115, 160, 205, 255),
                  3.0f);
    timeline.PopLaneClip();
}

bool instrument_combo(const char* label, int& program) {
    return ImGui::Combo(label, &program, kGeneralMidiPrograms.data(),
                        static_cast<int>(kGeneralMidiPrograms.size()));
}

} // namespace

void MidiClipLaneEditor::draw(Timeline& timeline, MidiClipArrangement& arrangement) {
    draw_lanes(timeline, arrangement);
}

void MidiClipLaneEditor::draw_header(ClipArrangement& base, int channel) {
    MidiClipArrangement& arrangement = midi(base);
    if (selected_channel_ == channel && has_selection(arrangement)) {
        ImGui::SameLine();
        int program = arrangement.clip(channel, selected_).program;
        ImGui::SetNextItemWidth(std::max(80.0f, ImGui::GetContentRegionAvail().x));
        if (instrument_combo("##instrument", program)) {
            arrangement.set_program(channel, selected_, program);
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("Instrument of the selected clip");
        }
    }
    ImGui::TextDisabled("%d clips", arrangement.clip_count(channel));
}

void MidiClipLaneEditor::draw_clip(Timeline& timeline, const ClipArrangement& arrangement,
                                   int channel, int index, int64_t start, const Look& look) {
    const ArrangedMidiClip& clip = midi(arrangement).clip(channel, index);
    const PianoRoll* piano = arrangement_ == &arrangement ? find_piano_roll(channel, index)
                                                          : nullptr;
    if (!piano) {
        draw_box(timeline, ticks_, clip, start, look.selected, look.preview);
        return;
    }
    ArrangedMidiClip live_clip = clip;
    live_clip.notes.clear();
    for (const audio_effect::PianoRollNote& note : piano->roll.GetNotes()) {
        const MidiClipNote live{note.pitch, clip.source_tick(beats_to_ticks(note.startBeat)),
                                beats_to_ticks(note.duration), note.velocity};
        live_clip.notes.push_back(live);
        live_clip.length =
            std::max(live_clip.length, live.start + live.duration - live_clip.offset);
    }
    draw_box(timeline, ticks_, live_clip, start, look.selected, look.preview);
}

void MidiClipLaneEditor::menu_header(ClipArrangement& base, int channel, int index,
                                     int64_t at) {
    MidiClipArrangement& arrangement = midi(base);
    if (index >= 0) {
        const ArrangedMidiClip& clip = arrangement.clip(channel, index);
        ImGui::TextDisabled("%s", clip.label.c_str());
        int program = clip.program;
        ImGui::SetNextItemWidth(220.0f);
        if (instrument_combo("Instrument", program)) {
            arrangement.set_program(channel, index, program);
        }
    } else {
        ImGui::TextDisabled("Channel %d at beat %.2f", channel + 1, ticks_to_beats(at));
    }
    ImGui::Separator();
    if (ImGui::MenuItem("New MIDI Track")) {
        const int count = arrangement.clip_count(channel);
        ArrangedMidiClip clip;
        clip.label = "MIDI Track";
        clip.start = at;
        clip.length = beats_to_ticks(song_grid().beats_per_bar());
        if (count > 0) {
            clip.program = arrangement.clip(channel, count - 1).program;
        }
        select(channel, arrangement.add(channel, std::move(clip)));
    }
}

bool MidiClipLaneEditor::open_clip(ClipArrangement& arrangement, int channel, int index) {
    open_piano_roll(midi(arrangement), channel, index);
    return true;
}

MidiClipLaneEditor::PianoRoll* MidiClipLaneEditor::find_piano_roll(int channel, int clip) {
    for (const auto& piano : piano_rolls_) {
        if (piano->channel == channel && piano->clip == clip) {
            return piano.get();
        }
    }
    return nullptr;
}

void MidiClipLaneEditor::open_piano_roll(MidiClipArrangement& arrangement, int channel,
                                         int clip) {
    if (arrangement_ != &arrangement) {
        piano_rolls_.clear();
        arrangement_ = &arrangement;
    }
    if (PianoRoll* piano = find_piano_roll(channel, clip)) {
        piano->focus = true;
        return;
    }
    int slot = 0;
    while (std::any_of(piano_rolls_.begin(), piano_rolls_.end(),
                       [slot](const auto& piano) { return piano->slot == slot; })) {
        ++slot;
    }
    auto piano = std::make_unique<PianoRoll>();
    piano->channel = channel;
    piano->clip = clip;
    piano->slot = slot;
    load_piano_roll(*piano);
    piano->roll.FrameNotes();
    piano_rolls_.push_back(std::move(piano));
}

void MidiClipLaneEditor::load_piano_roll(PianoRoll& piano) {
    const ArrangedMidiClip& clip = arrangement_->clip(piano.channel, piano.clip);
    piano.clip_start = clip.start;
    piano.clip_offset = clip.offset;
    piano.source_notes_by_id.clear();
    piano.roll.SetNoteEditCallback({});
    piano.roll.ClearNotes();
    for (const MidiClipNote& note : clip.notes) {
        const int id = piano.roll.AddNote(
            note.pitch, static_cast<float>(ticks_to_beats(clip.timeline_tick(note.start))),
            static_cast<float>(ticks_to_beats(note.duration)), note.velocity);
        piano.source_notes_by_id[id] = note;
    }
    PianoRoll* edited_roll = &piano;
    piano.roll.SetNoteEditCallback([this, edited_roll](const audio_effect::PianoRollNote& note,
                                                       bool insert) {
        PianoRoll& p = *edited_roll;
        if (!arrangement_ || p.channel >= arrangement_->channel_count() ||
            p.clip >= arrangement_->clip_count(p.channel)) {
            return;
        }
        if (insert) {
            const ArrangedMidiClip& clip = arrangement_->clip(p.channel, p.clip);
            MidiClipNote edited{note.pitch, clip.source_tick(beats_to_ticks(note.startBeat)),
                                beats_to_ticks(note.duration), note.velocity};
            arrangement_->edit_note(p.channel, p.clip, edited, true);
            p.source_notes_by_id[note.id] = edited;
            return;
        }
        const auto found = p.source_notes_by_id.find(note.id);
        if (found != p.source_notes_by_id.end()) {
            arrangement_->edit_note(p.channel, p.clip, found->second, false);
            p.source_notes_by_id.erase(found);
        }
    });
}

void MidiClipLaneEditor::close_piano_rolls() {
    piano_rolls_.clear();
    arrangement_ = nullptr;
}

void MidiClipLaneEditor::clip_removed(int channel, int clip) {
    piano_rolls_.erase(std::remove_if(piano_rolls_.begin(), piano_rolls_.end(),
                                      [&](const auto& piano) {
                                          return piano->channel == channel &&
                                                 piano->clip == clip;
                                      }),
                       piano_rolls_.end());
    for (const auto& piano : piano_rolls_) {
        if (piano->channel == channel && piano->clip > clip) {
            --piano->clip;
        }
    }
}

void MidiClipLaneEditor::clip_moved(int source_channel, int source_clip, int target_channel,
                                    int target_clip) {
    for (const auto& piano : piano_rolls_) {
        if (piano->channel == source_channel && piano->clip == source_clip) {
            piano->channel = target_channel;
            piano->clip = target_clip;
        } else if (source_channel != target_channel && piano->channel == source_channel &&
                   piano->clip > source_clip) {
            --piano->clip;
        }
    }
}

void MidiClipLaneEditor::render_window(MidiClipArrangement& arrangement, int node_id) {
    if (arrangement_ != &arrangement) {
        piano_rolls_.clear();
        return;
    }
    for (const auto& owned : piano_rolls_) {
        PianoRoll& piano = *owned;
        if (piano.channel >= arrangement.channel_count() ||
            piano.clip >= arrangement.clip_count(piano.channel)) {
            piano.open = false;
            continue;
        }
        const ArrangedMidiClip& clip = arrangement.clip(piano.channel, piano.clip);
        if (clip.start != piano.clip_start || clip.offset != piano.clip_offset) {
            load_piano_roll(piano);
        }
        piano.roll.SetBeatRange(static_cast<float>(ticks_to_beats(clip.start)),
                                static_cast<float>(ticks_to_beats(clip.end())));

        char title[256];
        std::snprintf(title, sizeof(title), "Piano Roll - Channel %d: %s###multi_midi_piano_%d_%d",
                      piano.channel + 1, clip.label.c_str(), node_id, piano.slot);
        ImGui::SetNextWindowSize(ImVec2(1000.0f, 600.0f), ImGuiCond_FirstUseEver);
        if (piano.focus) {
            ImGui::SetNextWindowFocus();
            piano.focus = false;
        }
        if (ImGui::Begin(title, &piano.open)) {
            int program = clip.program;
            ImGui::SetNextItemWidth(260.0f);
            if (instrument_combo("Instrument", program)) {
                arrangement.set_program(piano.channel, piano.clip, program);
            }
            render_song_piano_roll(piano.roll);
        }
        ImGui::End();
    }
    piano_rolls_.erase(std::remove_if(piano_rolls_.begin(), piano_rolls_.end(),
                                      [](const auto& piano) { return !piano->open; }),
                       piano_rolls_.end());
}
