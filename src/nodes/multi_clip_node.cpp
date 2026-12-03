#include "multi_clip_node.hpp"

#include "dsp/transport.hpp"
#include "imgui.h"
#include "ui/timeline_group.hpp"
#include "ui/transport_controls.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <iterator>

namespace {

const char* const kChannelPins[] = {"ch 1",  "ch 2",  "ch 3",  "ch 4",  "ch 5",  "ch 6",
                                    "ch 7",  "ch 8",  "ch 9",  "ch 10", "ch 11", "ch 12",
                                    "ch 13", "ch 14", "ch 15", "ch 16"};
static_assert(std::size(kChannelPins) == MultiClipNode::kMaxChannels, "one name per pin");

} // namespace

void MultiClipNode::get_inputs(int* count, const char* const** str) const {
    *count = 0;
    *str = nullptr;
}

void MultiClipNode::get_outputs(int* count, const char* const** str) const {
    *count = outputs_.load(std::memory_order_relaxed);
    *str = kChannelPins;
}

void MultiClipNode::set_channel_count(int channels) {
    arrangement().set_channel_count(std::clamp(channels, 1, kMaxChannels));
    update_outputs();
    channel_count_changed();
    sync();
}

void MultiClipNode::update_outputs() {
    outputs_.store(arrangement().channel_count(), std::memory_order_relaxed);
}

bool MultiClipNode::render_channel_controls() {
    transport_controls(true);
    int channels = channel_count();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Channels");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(std::max(60.0f, ImGui::GetContentRegionAvail().x));
    const bool changed = ImGui::InputInt("##channels", &channels);
    if (changed) {
        set_channel_count(channels);
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("One output pin and timeline lane per channel. Removing channels "
                          "drops their clips and links.");
    }
    return changed;
}

void MultiClipNode::render_window(int node_id) {
    draw_windows(node_id);
    sync();
}

bool MultiClipNode::render_timeline(Timeline& timeline, const char* title) {
    char note[48];
    std::snprintf(note, sizeof(note), "%d %s", channel_count(),
                  channel_count() == 1 ? "channel" : "channels");
    timeline_title_row(timeline, title, timeline_help(), note);
    draw_lanes(timeline);
    sync();
    return true;
}

void MultiClipNode::process(const float* const* /*inputs*/, int /*input_count*/,
                            size_t sample_count, float /*sample_rate*/) {
    // Every pin with a buffer, past the channel count too: until the UI drops a removed
    // channel's links, they play silence.
    std::array<float*, kMaxOutputs> outputs;
    for (int k = 0; k < kMaxOutputs; ++k) {
        outputs[k] = output_buffer(k);
    }
    if (!transport().block_playing()) {
        for (float* out : outputs) {
            if (out) {
                std::fill(out, out + sample_count, 0.0f);
            }
        }
        return;
    }
    play(outputs.data(), kMaxOutputs, transport().block_frame(), sample_count / 2);
}
