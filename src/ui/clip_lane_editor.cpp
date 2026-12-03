#include "clip_lane_editor.hpp"

#include "imgui.h"
#include "model/clip_arrangement.hpp"
#include "model/clip_clipboard.hpp"
#include "model/clip_timebase.hpp"
#include "model/tempo_grid.hpp"
#include "ui/timeline.hpp"

#include <algorithm>
#include <cstdio>

namespace {

constexpr double kEdgePixels = 6.0;
constexpr double kSnapPixels = 8.0;

} // namespace

ClipSnap ClipLaneEditor::snap(const ClipArrangement& arrangement,
                              double seconds_per_pixel) const {
    return ClipSnap{arrangement, song_grid(), timebase(), kSnapPixels * seconds_per_pixel};
}

void ClipLaneEditor::select(int channel, int index) {
    selected_channel_ = index >= 0 ? channel : -1;
    selected_ = index;
}

bool ClipLaneEditor::has_selection(const ClipArrangement& arrangement) const {
    return selected_channel_ >= 0 && selected_channel_ < arrangement.channel_count() &&
           selected_ >= 0 && selected_ < arrangement.clip_count(selected_channel_);
}

ClipLaneEditor::Hit ClipLaneEditor::hit_test(const ClipArrangement& arrangement, int channel,
                                             double seconds, double seconds_per_pixel) const {
    const ClipTimebase& time = timebase();
    // The last drawn is on top.
    for (int i = arrangement.clip_count(channel) - 1; i >= 0; --i) {
        const Clip& c = arrangement.clip(channel, i);
        if (c.end() <= c.start) {
            continue;
        }
        const double start = time.seconds_at(c.start);
        const double end = time.seconds_at(c.end());
        if (seconds < start || seconds >= end) {
            continue;
        }
        const double edge = std::min(kEdgePixels * seconds_per_pixel, (end - start) / 3.0);
        if (seconds - start < edge) {
            return {i, Grab::Start};
        }
        if (end - seconds <= edge) {
            return {i, Grab::End};
        }
        return {i, Grab::Body};
    }
    return {};
}

bool ClipLaneEditor::dragged_clip_valid(const ClipArrangement& arrangement) const {
    return drag_channel_ >= 0 && drag_channel_ < arrangement.channel_count() &&
           drag_index_ >= 0 && drag_index_ < arrangement.clip_count(drag_channel_);
}

void ClipLaneEditor::remove(ClipArrangement& arrangement, int channel, int index) {
    clip_removed(channel, index);
    arrangement.remove(channel, index);
    select(-1, -1);
    dragging_ = Grab::None;
}

void ClipLaneEditor::draw_lanes(Timeline& timeline, ClipArrangement& arrangement) {
    const ClipTimebase& time = timebase();
    const double seconds_per_pixel = timeline.SecondsPerPixel();
    const double mouse_seconds = timeline.MouseSeconds();
    const int64_t mouse = time.position_at(mouse_seconds);
    const ClipSnap snapping = snap(arrangement, seconds_per_pixel);
    if (drag_channel_ >= arrangement.channel_count()) {
        dragging_ = Grab::None;
        preview_channel_ = -1;
    }

    int hovered_channel = -1;
    for (int ch = 0; ch < arrangement.channel_count(); ++ch) {
        const int count = arrangement.clip_count(ch);
        char id[32];
        std::snprintf(id, sizeof(id), "%s%d", track_prefix_, ch);
        timeline.BeginTrack(id);
        ImGui::PushID(ch);
        ImGui::Text("Channel %d", ch + 1);
        draw_header(arrangement, ch);
        ImGui::PopID();

        const ImVec2 mouse_position = ImGui::GetIO().MousePos;
        const ImVec2 lane_min = timeline.LaneMin();
        const ImVec2 lane_max = timeline.LaneMax();
        const bool mouse_in_lane = mouse_position.x >= lane_min.x &&
                                   mouse_position.x < lane_max.x &&
                                   mouse_position.y >= lane_min.y &&
                                   mouse_position.y < lane_max.y;
        const bool hovered = timeline.LaneHovered();
        const Hit hit =
            hovered ? hit_test(arrangement, ch, mouse_seconds, seconds_per_pixel) : Hit{};
        if (hovered || (dragging_ == Grab::Body && mouse_in_lane)) {
            hovered_channel = ch;
        }
        if (timeline.LaneActivated()) {
            select(ch, hit.index);
            if (hit.index >= 0) {
                const Clip& c = arrangement.clip(ch, hit.index);
                dragging_ = hit.part;
                drag_channel_ = ch;
                drag_index_ = hit.index;
                grab_ = mouse - (hit.part == Grab::End ? c.end() : c.start);
                if (hit.part == Grab::Body) {
                    preview_channel_ = ch;
                    preview_start_ = c.start;
                }
            }
            if (hovered && hit.index >= 0 &&
                ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) &&
                open_clip(arrangement, ch, hit.index)) {
                dragging_ = Grab::None;
                drag_channel_ = -1;
                drag_index_ = -1;
                preview_channel_ = -1;
            }
        }

        if (dragging_ == Grab::Body && mouse_in_lane &&
            (ImGui::IsMouseDown(ImGuiMouseButton_Left) ||
             ImGui::IsMouseReleased(ImGuiMouseButton_Left)) &&
            dragged_clip_valid(arrangement)) {
            const Clip& c = arrangement.clip(drag_channel_, drag_index_);
            preview_channel_ = ch;
            preview_start_ = snapping.start(std::max<int64_t>(mouse - grab_, 0),
                                            c.end() - c.start, drag_channel_, drag_index_);
        }

        const bool dragging_here = dragging_ != Grab::None && drag_channel_ == ch &&
                                   drag_index_ < count;
        if (dragging_here && !timeline.LaneActive() &&
            !ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
            !ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            dragging_ = Grab::None;
            preview_channel_ = -1;
        } else if (dragging_here) {
            if (dragging_ == Grab::Start) {
                arrangement.trim_start(ch, drag_index_,
                                       snapping.edge(mouse - grab_, ch, drag_index_));
            } else if (dragging_ == Grab::End) {
                arrangement.trim_end(ch, drag_index_,
                                     snapping.edge(mouse - grab_, ch, drag_index_));
            }
        }

        const Grab edge = dragging_here ? dragging_ : hit.part;
        if ((hovered || dragging_here) && (edge == Grab::Start || edge == Grab::End)) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        }
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            open_menu_ = true;
            menu_channel_ = ch;
            menu_position_ = mouse;
            menu_clip_ = hit.index;
            menu_seconds_per_pixel_ = seconds_per_pixel;
            if (hit.index >= 0) {
                select(ch, hit.index);
            }
        }

        for (int i = 0; i < count; ++i) {
            const bool dragged =
                dragging_ != Grab::None && drag_channel_ == ch && drag_index_ == i;
            if (dragged && dragging_ == Grab::Body) {
                continue;
            }
            Look look;
            look.selected = selected_channel_ == ch && selected_ == i;
            look.dragged = dragged;
            draw_clip(timeline, arrangement, ch, i, arrangement.clip(ch, i).start, look);
        }
        if (dragging_ == Grab::Body && preview_channel_ == ch &&
            dragged_clip_valid(arrangement)) {
            draw_clip(timeline, arrangement, drag_channel_, drag_index_, preview_start_,
                      Look{true, true, true});
        }
        timeline.EndTrack();
    }

    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
        if (dragging_ == Grab::Body && hovered_channel >= 0 &&
            dragged_clip_valid(arrangement)) {
            int index = drag_index_;
            if (preview_channel_ == drag_channel_) {
                arrangement.move(drag_channel_, drag_index_, preview_start_);
            } else if (preview_channel_ >= 0 &&
                       preview_channel_ < arrangement.channel_count()) {
                index = arrangement.move_to_channel(drag_channel_, drag_index_,
                                                    preview_channel_, preview_start_);
            }
            clip_moved(drag_channel_, drag_index_, preview_channel_, index);
            select(preview_channel_, index);
        }
        dragging_ = Grab::None;
        preview_channel_ = -1;
    }
    handle_keys(timeline, arrangement, hovered_channel);
    context_menu(arrangement);
}

void ClipLaneEditor::handle_keys(const Timeline& timeline, ClipArrangement& arrangement,
                                 int hovered) {
    if (hovered < 0 || ImGui::GetIO().WantTextInput) {
        return;
    }
    const bool selection = has_selection(arrangement);
    if (selection &&
        (ImGui::IsKeyPressed(ImGuiKey_Delete) || ImGui::IsKeyPressed(ImGuiKey_Backspace))) {
        remove(arrangement, selected_channel_, selected_);
        return;
    }
    if (selection && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C)) {
        clip_clipboard::copy(arrangement.clip(selected_channel_, selected_));
    }
    if (selection && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_X)) {
        clip_clipboard::copy(arrangement.clip(selected_channel_, selected_));
        remove(arrangement, selected_channel_, selected_);
        return;
    }
    if (selection && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_D)) {
        select(selected_channel_, arrangement.duplicate(selected_channel_, selected_));
    }
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_V)) {
        const int index = paste(arrangement, hovered,
                                timebase().position_at(timeline.MouseSeconds()),
                                timeline.SecondsPerPixel());
        if (index >= 0) {
            select(hovered, index);
        }
    }
}

bool ClipLaneEditor::can_paste(const ClipArrangement& arrangement) {
    const Clip* copied = clip_clipboard::get();
    return copied && arrangement.holds(*copied);
}

int ClipLaneEditor::paste(ClipArrangement& arrangement, int channel, int64_t position,
                          double seconds_per_pixel) {
    if (!can_paste(arrangement) || channel < 0 || channel >= arrangement.channel_count()) {
        return -1;
    }
    const Clip& copied = *clip_clipboard::get();
    const int64_t start =
        snap(arrangement, seconds_per_pixel).start(position, copied.end() - copied.start);
    return arrangement.add_copy(channel, copied, start);
}

void ClipLaneEditor::context_menu(ClipArrangement& arrangement) {
    if (open_menu_) {
        ImGui::OpenPopup(menu_id_);
        open_menu_ = false;
    }
    if (!ImGui::BeginPopup(menu_id_)) {
        return;
    }
    if (menu_channel_ >= arrangement.channel_count()) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    const bool on_clip = menu_clip_ >= 0 && menu_clip_ < arrangement.clip_count(menu_channel_);
    const int64_t at = snap(arrangement, menu_seconds_per_pixel_).edge(menu_position_);
    menu_header(arrangement, menu_channel_, on_clip ? menu_clip_ : -1, at);
    if (ImGui::MenuItem("Paste", "Ctrl+V", false, can_paste(arrangement))) {
        select(menu_channel_,
               paste(arrangement, menu_channel_, menu_position_, menu_seconds_per_pixel_));
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Copy", "Ctrl+C", false, on_clip)) {
        clip_clipboard::copy(arrangement.clip(menu_channel_, menu_clip_));
    }
    if (ImGui::MenuItem("Cut", "Ctrl+X", false, on_clip)) {
        clip_clipboard::copy(arrangement.clip(menu_channel_, menu_clip_));
        remove(arrangement, menu_channel_, menu_clip_);
    }
    if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, on_clip)) {
        select(menu_channel_, arrangement.duplicate(menu_channel_, menu_clip_));
    }
    if (ImGui::MenuItem("Delete", "Del", false, on_clip)) {
        remove(arrangement, menu_channel_, menu_clip_);
    }
    ImGui::EndPopup();
}
