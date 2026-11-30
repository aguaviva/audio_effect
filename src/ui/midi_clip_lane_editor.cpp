#include "midi_clip_lane_editor.hpp"

#include "imgui.h"
#include "model/general_midi_programs.hpp"
#include "model/clip_arrangement_midi.hpp"
#include "model/clip_clipboard_midi.hpp"
#include "model/tempo_grid.hpp"
#include "ui/timeline.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace {

constexpr double kEdgePixels = 6.0;
constexpr double kSnapPixels = 8.0;

void draw_clip(Timeline& timeline, const ArrangedMidiClip& clip, double start,
               bool selected, bool preview) {
    const TempoGrid& grid = song_grid();
    const double end = start + clip.length;
    const double start_seconds = grid.seconds_at_beat(start);
    const double end_seconds = grid.seconds_at_beat(end);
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
            const double note_start = std::max(note.start, clip.offset);
            const double note_end = std::min(note.start + note.duration,
                                             clip.offset + clip.length);
            if (note_start >= note_end) {
                continue;
            }
            const double placed_start = start + clip.timeline_beat(note_start) - clip.start;
            const double placed_end = start + clip.timeline_beat(note_end) - clip.start;
            const float nx0 = timeline.XAt(grid.seconds_at_beat(placed_start));
            const float nx1 = std::max(timeline.XAt(grid.seconds_at_beat(placed_end)), nx0 + 1.0f);
            const float y = bottom - 2.0f -
                            static_cast<float>(note.pitch - base + 1) * row;
            draw->AddRectFilled(ImVec2(nx0, y), ImVec2(nx1, y + std::max(row - 1.0f, 1.0f)),
                                note_color);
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

} // namespace

MidiClipLaneEditor::Hit MidiClipLaneEditor::hit_test(const MidiClipArrangement& arrangement,
                                                      int channel, double beat,
                                                      double seconds_per_pixel) const {
    const auto& clips = arrangement.clips(channel);
    const TempoGrid& grid = song_grid();
    for (int i = static_cast<int>(clips.size()) - 1; i >= 0; --i) {
        const ArrangedMidiClip& clip = clips[i];
        if (beat < clip.start || beat >= clip.end()) {
            continue;
        }
        const double edge_seconds = kEdgePixels * seconds_per_pixel;
        if (grid.seconds_at_beat(beat) - grid.seconds_at_beat(clip.start) < edge_seconds) {
            return {i, Grab::Start};
        }
        if (grid.seconds_at_beat(clip.end()) - grid.seconds_at_beat(beat) <= edge_seconds) {
            return {i, Grab::End};
        }
        return {i, Grab::Body};
    }
    return {};
}

void MidiClipLaneEditor::select(int channel, int index) {
    selected_channel_ = index >= 0 ? channel : -1;
    selected_ = index;
}

bool MidiClipLaneEditor::has_selection(const MidiClipArrangement& arrangement) const {
    return selected_channel_ >= 0 && selected_channel_ < arrangement.channel_count() &&
           selected_ >= 0 &&
           selected_ < static_cast<int>(arrangement.clips(selected_channel_).size());
}

double MidiClipLaneEditor::snap_edge(const MidiClipArrangement& arrangement, double beat,
                                     double seconds_per_pixel, int channel, int index) const {
    const TempoGrid& grid = song_grid();
    const double seconds = grid.seconds_at_beat(beat);
    double snapped = grid.snap_beat(beat);
    double best = std::abs(grid.seconds_at_beat(snapped) - seconds);
    const double tolerance = kSnapPixels * seconds_per_pixel;
    for (int ch = 0; ch < arrangement.channel_count(); ++ch) {
        const auto& clips = arrangement.clips(ch);
        for (int i = 0; i < static_cast<int>(clips.size()); ++i) {
            if (ch == channel && i == index) {
                continue;
            }
            for (double edge : {clips[i].start, clips[i].end()}) {
                const double distance = std::abs(grid.seconds_at_beat(edge) - seconds);
                if (distance <= tolerance && distance < best) {
                    best = distance;
                    snapped = edge;
                }
            }
        }
    }
    return std::max(0.0, snapped);
}

double MidiClipLaneEditor::snap_start(const MidiClipArrangement& arrangement, double beat,
                                      double length, double seconds_per_pixel, int channel,
                                      int index) const {
    const TempoGrid& grid = song_grid();
    const double by_start = snap_edge(arrangement, beat, seconds_per_pixel, channel, index);
    const double by_end = snap_edge(arrangement, beat + length, seconds_per_pixel, channel, index) -
                          length;
    if (by_end >= 0.0 &&
        std::abs(grid.seconds_at_beat(by_end) - grid.seconds_at_beat(beat)) <
            std::abs(grid.seconds_at_beat(by_start) - grid.seconds_at_beat(beat))) {
        return by_end;
    }
    return by_start;
}

int MidiClipLaneEditor::paste(MidiClipArrangement& arrangement, int channel, double beat,
                              double seconds_per_pixel) {
    const ArrangedMidiClip* copied = clip_clipboard_midi::get();
    if (!copied || channel < 0 || channel >= arrangement.channel_count()) {
        return -1;
    }
    ArrangedMidiClip clip = *copied;
    clip.start = snap_start(arrangement, beat, clip.length, seconds_per_pixel);
    return arrangement.add(channel, std::move(clip));
}

void MidiClipLaneEditor::open_piano_roll(MidiClipArrangement& arrangement, int channel,
                                         int clip_index) {
    const ArrangedMidiClip& clip = arrangement.clips(channel)[clip_index];
    if (piano_roll_open_ && editing_arrangement_ == &arrangement &&
        editing_channel_ == channel && editing_clip_ == clip_index &&
        editing_clip_start_ == clip.start && editing_clip_offset_ == clip.offset) {
        return;
    }

    editing_arrangement_ = &arrangement;
    editing_channel_ = channel;
    editing_clip_ = clip_index;
    editing_clip_start_ = clip.start;
    editing_clip_offset_ = clip.offset;
    piano_roll_open_ = true;
    source_notes_by_id_.clear();
    piano_roll_.SetNoteEditCallback({});
    piano_roll_.ClearNotes();

    const TempoGrid& grid = song_grid();
    piano_roll_.SetTimeSignature(grid.numerator(), grid.denominator());
    piano_roll_.SetTempoMap(grid.tempo_map());
    piano_roll_.SetGridDivision(grid.division());
    piano_roll_.SetBeatRange(static_cast<float>(clip.start), static_cast<float>(clip.end()));
    for (const MidiClipNote& note : clip.notes) {
        const int id = piano_roll_.AddNote(note.pitch,
                                           static_cast<float>(clip.timeline_beat(note.start)),
                                           static_cast<float>(note.duration), note.velocity);
        source_notes_by_id_[id] = note;
    }
    piano_roll_.SetNoteEditCallback([this](const audio_effect::PianoRollNote& note,
                                           bool insert) {
        if (!editing_arrangement_ || editing_channel_ < 0 || editing_clip_ < 0 ||
            editing_channel_ >= editing_arrangement_->channel_count() ||
            editing_clip_ >= static_cast<int>(
                                 editing_arrangement_->clips(editing_channel_).size())) {
            return;
        }
        if (insert) {
            const ArrangedMidiClip& clip =
                editing_arrangement_->clips(editing_channel_)[editing_clip_];
            MidiClipNote edited{note.pitch, clip.source_beat(note.startBeat), note.duration,
                                note.velocity};
            editing_arrangement_->edit_note(editing_channel_, editing_clip_, edited, true);
            source_notes_by_id_[note.id] = edited;
            return;
        }
        const auto found = source_notes_by_id_.find(note.id);
        if (found != source_notes_by_id_.end()) {
            editing_arrangement_->edit_note(editing_channel_, editing_clip_, found->second,
                                            false);
            source_notes_by_id_.erase(found);
        }
    });
    piano_roll_.FrameNotes();
}

void MidiClipLaneEditor::close_piano_roll() {
    piano_roll_open_ = false;
    editing_arrangement_ = nullptr;
    editing_channel_ = -1;
    editing_clip_ = -1;
    editing_clip_start_ = -1.0;
    editing_clip_offset_ = 0.0;
    source_notes_by_id_.clear();
    piano_roll_.SetNoteEditCallback({});
    piano_roll_.ClearNotes();
    piano_roll_.ClearBeatRange();
}

void MidiClipLaneEditor::clip_removed(int channel, int clip_index) {
    if (editing_channel_ != channel) {
        return;
    }
    if (editing_clip_ == clip_index) {
        close_piano_roll();
    } else if (editing_clip_ > clip_index) {
        --editing_clip_;
    }
}

void MidiClipLaneEditor::clip_moved(int source_channel, int source_clip, int target_channel,
                                    int target_clip) {
    if (editing_channel_ == source_channel && editing_clip_ == source_clip) {
        editing_channel_ = target_channel;
        editing_clip_ = target_clip;
    } else if (editing_channel_ == source_channel && editing_clip_ > source_clip) {
        --editing_clip_;
    }
}

void MidiClipLaneEditor::render_window(MidiClipArrangement& arrangement) {
    if (!piano_roll_open_) {
        return;
    }
    if (editing_arrangement_ != &arrangement || editing_channel_ < 0 ||
        editing_channel_ >= arrangement.channel_count() || editing_clip_ < 0 ||
        editing_clip_ >= static_cast<int>(arrangement.clips(editing_channel_).size())) {
        close_piano_roll();
        return;
    }

    open_piano_roll(arrangement, editing_channel_, editing_clip_);
    const ArrangedMidiClip& clip = arrangement.clips(editing_channel_)[editing_clip_];
    const TempoGrid& grid = song_grid();
    piano_roll_.SetTimeSignature(grid.numerator(), grid.denominator());
    piano_roll_.SetTempoMap(grid.tempo_map());
    piano_roll_.SetGridDivision(grid.division());
    piano_roll_.SetBeatRange(static_cast<float>(clip.start), static_cast<float>(clip.end()));

    char title[256];
    std::snprintf(title, sizeof(title), "Piano Roll - Channel %d: %s###multi_midi_piano_%p",
                  editing_channel_ + 1, clip.label.c_str(), static_cast<void*>(this));
    ImGui::SetNextWindowSize(ImVec2(1000.0f, 600.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin(title, &piano_roll_open_)) {
        piano_roll_.Render("##piano_roll", ImVec2(0.0f, 520.0f));
    }
    ImGui::End();
    if (!piano_roll_open_) {
        close_piano_roll();
    }
}

void MidiClipLaneEditor::draw(Timeline& timeline, MidiClipArrangement& arrangement) {
    const TempoGrid& grid = song_grid();
    const double seconds_per_pixel = timeline.SecondsPerPixel();
    const double mouse_beat = grid.beat_at_seconds(timeline.MouseSeconds());
    const auto draw_arranged_clip = [&](int channel, int index, double start, bool selected,
                                        bool preview) {
        const ArrangedMidiClip& clip = arrangement.clips(channel)[index];
        if (piano_roll_open_ && editing_arrangement_ == &arrangement &&
            editing_channel_ == channel && editing_clip_ == index) {
            ArrangedMidiClip live_clip = clip;
            live_clip.notes.clear();
            for (const audio_effect::PianoRollNote& note : piano_roll_.GetNotes()) {
                live_clip.notes.push_back(
                    {note.pitch, note.startBeat, note.duration, note.velocity});
                live_clip.length = std::max(live_clip.length,
                                            note.startBeat + note.duration - live_clip.offset);
            }
            draw_clip(timeline, live_clip, start, selected, preview);
        } else {
            draw_clip(timeline, clip, start, selected, preview);
        }
    };
    if (drag_channel_ >= arrangement.channel_count()) {
        dragging_ = Grab::None;
        preview_channel_ = -1;
    }

    int hovered_channel = -1;
    for (int channel = 0; channel < arrangement.channel_count(); ++channel) {
        const auto& clips = arrangement.clips(channel);
        char id[32];
        std::snprintf(id, sizeof(id), "midi_lane%d", channel);
        timeline.BeginTrack(id);
        ImGui::PushID(channel);
        ImGui::Text("Channel %d", channel + 1);
        ImGui::SameLine();
        int program = arrangement.program(channel);
        ImGui::SetNextItemWidth(std::max(80.0f, ImGui::GetContentRegionAvail().x));
        if (ImGui::Combo("##instrument", &program, kGeneralMidiPrograms.data(),
                         static_cast<int>(kGeneralMidiPrograms.size()))) {
            arrangement.set_program(channel, program);
        }
        ImGui::PopID();
        ImGui::TextDisabled("%zu clips", clips.size());

        const ImVec2 mouse_position = ImGui::GetIO().MousePos;
        const ImVec2 lane_min = timeline.LaneMin();
        const ImVec2 lane_max = timeline.LaneMax();
        const bool mouse_in_lane = mouse_position.x >= lane_min.x &&
                                   mouse_position.x < lane_max.x &&
                                   mouse_position.y >= lane_min.y &&
                                   mouse_position.y < lane_max.y;
        const bool hovered = timeline.LaneHovered();
        const Hit hit = hovered ? hit_test(arrangement, channel, mouse_beat, seconds_per_pixel)
                                : Hit{};
        if (hovered || (dragging_ == Grab::Body && mouse_in_lane)) {
            hovered_channel = channel;
        }
        if (timeline.LaneActivated()) {
            select(channel, hit.index);
            if (hit.index >= 0) {
                const ArrangedMidiClip& clip = clips[hit.index];
                dragging_ = hit.part;
                drag_channel_ = channel;
                drag_index_ = hit.index;
                grab_beat_ = mouse_beat - (hit.part == Grab::End ? clip.end() : clip.start);
                if (hit.part == Grab::Body) {
                    preview_channel_ = channel;
                    preview_start_ = clip.start;
                }
            }
            if (hovered && hit.index >= 0 &&
                ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                open_piano_roll(arrangement, channel, hit.index);
                dragging_ = Grab::None;
                drag_channel_ = -1;
                drag_index_ = -1;
                preview_channel_ = -1;
                timeline.ClaimLane();
            }
        }

        if (dragging_ == Grab::Body && mouse_in_lane &&
            (ImGui::IsMouseDown(ImGuiMouseButton_Left) ||
             ImGui::IsMouseReleased(ImGuiMouseButton_Left)) &&
            drag_channel_ >= 0 && drag_channel_ < arrangement.channel_count() &&
            drag_index_ >= 0 &&
            drag_index_ < static_cast<int>(arrangement.clips(drag_channel_).size())) {
            const ArrangedMidiClip& clip = arrangement.clips(drag_channel_)[drag_index_];
            preview_channel_ = channel;
            preview_start_ = snap_start(arrangement, std::max(mouse_beat - grab_beat_, 0.0),
                                        clip.length, seconds_per_pixel, drag_channel_, drag_index_);
        }

        const bool dragging_here = dragging_ != Grab::None && drag_channel_ == channel &&
                                   drag_index_ < static_cast<int>(clips.size());
        if (dragging_here && !timeline.LaneActive() &&
            !ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
            !ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            dragging_ = Grab::None;
            preview_channel_ = -1;
        } else if (dragging_here) {
            timeline.ClaimLane();
            const double at = mouse_beat - grab_beat_;
            switch (dragging_) {
            case Grab::Body:
                break;
            case Grab::Start:
                arrangement.trim_start(channel, drag_index_,
                                       snap_edge(arrangement, at, seconds_per_pixel,
                                                 channel, drag_index_));
                break;
            case Grab::End:
                arrangement.trim_end(channel, drag_index_,
                                     snap_edge(arrangement, at, seconds_per_pixel,
                                               channel, drag_index_));
                break;
            case Grab::None:
                break;
            }
        }

        const Grab edge = dragging_here ? dragging_ : hit.part;
        if ((hovered || dragging_here) && (edge == Grab::Start || edge == Grab::End)) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        }
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            open_menu_ = true;
            menu_channel_ = channel;
            menu_beat_ = mouse_beat;
            menu_clip_ = hit.index;
            menu_seconds_per_pixel_ = seconds_per_pixel;
            if (hit.index >= 0) {
                select(channel, hit.index);
            }
        }

        for (int i = 0; i < static_cast<int>(clips.size()); ++i) {
            if (dragging_ == Grab::Body && drag_channel_ == channel && drag_index_ == i) {
                continue;
            }
            draw_arranged_clip(channel, i, clips[i].start,
                               selected_channel_ == channel && selected_ == i, false);
        }
        if (dragging_ == Grab::Body && preview_channel_ == channel && drag_channel_ >= 0 &&
            drag_channel_ < arrangement.channel_count() && drag_index_ >= 0 &&
            drag_index_ < static_cast<int>(arrangement.clips(drag_channel_).size())) {
            draw_arranged_clip(drag_channel_, drag_index_, preview_start_, true, true);
        }
        timeline.EndTrack();
    }

    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        if (dragging_ == Grab::Body && hovered_channel >= 0 &&
            drag_channel_ >= 0 && drag_channel_ < arrangement.channel_count() &&
            drag_index_ >= 0 &&
            drag_index_ < static_cast<int>(arrangement.clips(drag_channel_).size())) {
            int index = drag_index_;
            const int source_channel = drag_channel_;
            const int source_clip = drag_index_;
            if (preview_channel_ == drag_channel_) {
                arrangement.move(drag_channel_, drag_index_, preview_start_);
            } else if (preview_channel_ >= 0 &&
                       preview_channel_ < arrangement.channel_count()) {
                index = arrangement.move_to_channel(drag_channel_, drag_index_, preview_channel_,
                                                     preview_start_);
            }
            clip_moved(source_channel, source_clip, preview_channel_, index);
            select(preview_channel_, index);
        }
        dragging_ = Grab::None;
        preview_channel_ = -1;
    }
    handle_keys(timeline, arrangement, hovered_channel);
    context_menu(arrangement);
}

void MidiClipLaneEditor::handle_keys(const Timeline& timeline, MidiClipArrangement& arrangement,
                                     int hovered) {
    if (hovered < 0 || ImGui::GetIO().WantTextInput) {
        return;
    }
    const bool selection = has_selection(arrangement);
    if (selection && (ImGui::IsKeyPressed(ImGuiKey_Delete) ||
                      ImGui::IsKeyPressed(ImGuiKey_Backspace))) {
        clip_removed(selected_channel_, selected_);
        arrangement.remove(selected_channel_, selected_);
        select(-1, -1);
        dragging_ = Grab::None;
        return;
    }
    if (selection && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C)) {
        clip_clipboard_midi::copy(arrangement.clips(selected_channel_)[selected_]);
    }
    if (selection && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_X)) {
        clip_clipboard_midi::copy(arrangement.clips(selected_channel_)[selected_]);
        clip_removed(selected_channel_, selected_);
        arrangement.remove(selected_channel_, selected_);
        select(-1, -1);
        dragging_ = Grab::None;
        return;
    }
    if (selection && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_D)) {
        select(selected_channel_, arrangement.duplicate(selected_channel_, selected_));
    }
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_V)) {
        const int index = paste(arrangement, hovered,
                                song_grid().beat_at_seconds(timeline.MouseSeconds()),
                                timeline.SecondsPerPixel());
        if (index >= 0) {
            select(hovered, index);
        }
    }
}

void MidiClipLaneEditor::context_menu(MidiClipArrangement& arrangement) {
    if (open_menu_) {
        ImGui::OpenPopup("##midi_clip_menu");
        open_menu_ = false;
    }
    if (!ImGui::BeginPopup("##midi_clip_menu")) {
        return;
    }
    if (menu_channel_ >= arrangement.channel_count()) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    const auto& clips = arrangement.clips(menu_channel_);
    const bool on_clip = menu_clip_ >= 0 && menu_clip_ < static_cast<int>(clips.size());
    const double at = snap_edge(arrangement, menu_beat_, menu_seconds_per_pixel_);
    if (on_clip) {
        ImGui::TextDisabled("%s", clips[menu_clip_].label.c_str());
    } else {
        ImGui::TextDisabled("Channel %d at beat %.2f", menu_channel_ + 1, at);
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Paste MIDI track", "Ctrl+V", false,
                        clip_clipboard_midi::get() != nullptr)) {
        select(menu_channel_, paste(arrangement, menu_channel_, menu_beat_,
                                    menu_seconds_per_pixel_));
    }
    if (ImGui::MenuItem("New MIDI Track")) {
        ArrangedMidiClip clip;
        clip.label = "MIDI Track";
        clip.start = at;
        clip.length = song_grid().beats_per_bar();
        select(menu_channel_, arrangement.add(menu_channel_, std::move(clip)));
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Copy", "Ctrl+C", false, on_clip)) {
        clip_clipboard_midi::copy(clips[menu_clip_]);
    }
    if (ImGui::MenuItem("Cut", "Ctrl+X", false, on_clip)) {
        clip_clipboard_midi::copy(clips[menu_clip_]);
        clip_removed(menu_channel_, menu_clip_);
        arrangement.remove(menu_channel_, menu_clip_);
        select(-1, -1);
        dragging_ = Grab::None;
    }
    if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, on_clip)) {
        select(menu_channel_, arrangement.duplicate(menu_channel_, menu_clip_));
    }
    if (ImGui::MenuItem("Delete", "Del", false, on_clip)) {
        clip_removed(menu_channel_, menu_clip_);
        arrangement.remove(menu_channel_, menu_clip_);
        select(-1, -1);
        dragging_ = Grab::None;
    }
    ImGui::EndPopup();
}
