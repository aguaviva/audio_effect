#include "clip_lane_editor_wav.hpp"

#include "imgui.h"
#include "model/clip_arrangement_wav.hpp"
#include "model/container_wav.hpp"
#include "ui/message_box.hpp"
#include "ui/timeline.hpp"
#include "ui/timeline_wav_lane.hpp"

#include <algorithm>
#include <cstring>
#include <string>

namespace {

const char* leaf_of(const std::string& path) {
    const char* slash = std::strrchr(path.c_str(), '/');
    return slash ? slash + 1 : path.c_str();
}

WavClipArrangement& wav(ClipArrangement& arrangement) {
    return static_cast<WavClipArrangement&>(arrangement);
}

const WavClipArrangement& wav(const ClipArrangement& arrangement) {
    return static_cast<const WavClipArrangement&>(arrangement);
}

} // namespace

void WavClipLaneEditor::draw(Timeline& timeline, WavClipArrangement& arrangement) {
    draw_lanes(timeline, arrangement);
}

void WavClipLaneEditor::poll(WavClipArrangement& arrangement, ContainerWav& library) {
    const std::string picked = picker_.poll();
    if (picked.empty() || load_channel_ >= arrangement.channel_count()) {
        return;
    }
    const ContainerWav::Entry& file = library.get(picked);
    if (!file.wav) {
        show_error("Could not load " + picked + ":\n" + file.error);
        return;
    }
    ArrangedWavClip clip;
    clip.label = picked;
    clip.start = load_frame_;
    clip.wav = file.wav;
    clip.peaks = file.peaks;
    select(load_channel_, arrangement.add(load_channel_, std::move(clip)));
}

void WavClipLaneEditor::open_picker(const WavClipArrangement& arrangement, int channel,
                                    int64_t frame) {
    load_channel_ = channel;
    load_frame_ = frame;
    const int count = arrangement.clip_count(channel);
    picker_.open(count > 0 ? arrangement.clip(channel, count - 1).label : std::string());
}

void WavClipLaneEditor::draw_header(ClipArrangement& base, int channel) {
    const WavClipArrangement& arrangement = wav(base);
    const int count = arrangement.clip_count(channel);
    ImGui::SameLine();
    if (ImGui::SmallButton("Load...")) {
        int64_t end = 0;
        for (int i = 0; i < count; ++i) {
            end = std::max(end, arrangement.clip(channel, i).end());
        }
        open_picker(arrangement, channel, end);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Adds a WAV after the last clip; right-click the lane to add one "
                          "anywhere");
    }
    std::string error;
    for (int i = 0; i < count && error.empty(); ++i) {
        error = arrangement.clip(channel, i).error;
    }
    if (!error.empty()) {
        ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.4f, 1.0f), "%s", error.c_str());
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("%s", error.c_str());
        }
    } else if (count == 1) {
        ImGui::TextDisabled("%s", leaf_of(arrangement.clip(channel, 0).label));
    } else if (count == 0) {
        ImGui::TextDisabled("(empty)");
    } else {
        ImGui::TextDisabled("%d clips", count);
    }
}

void WavClipLaneEditor::draw_clip(Timeline& timeline, const ClipArrangement& arrangement,
                                  int channel, int index, int64_t start, const Look& look) {
    const ArrangedWavClip& c = wav(arrangement).clip(channel, index);
    if (c.frames() == 0) {
        return;
    }
    ClipStyle style;
    style.offset = static_cast<size_t>(c.offset);
    style.length = static_cast<size_t>(c.frames());
    style.label = leaf_of(c.label);
    style.highlight = look.dragged;
    style.selected = look.selected;
    draw_wav_clip(timeline, *c.wav, *c.peaks, frames_.seconds_at(start), sample_rate_, style);
}

void WavClipLaneEditor::menu_header(ClipArrangement& arrangement, int channel, int index,
                                    int64_t at) {
    if (index >= 0) {
        ImGui::TextDisabled("%s", leaf_of(arrangement.clip(channel, index).label));
    } else {
        ImGui::TextDisabled("Channel %d at %.2f s", channel + 1, frames_.seconds_at(at));
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Load WAV...")) {
        open_picker(wav(arrangement), channel, at);
    }
}
