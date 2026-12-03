#pragma once

#include "dsp/clip_player.hpp"
#include "model/clip_arrangement_wav.hpp"
#include "model/container_wav.hpp"
#include "nodes/multi_clip_node.hpp"
#include "ui/clip_lane_editor_wav.hpp"

#include <cstdint>
#include <string>

// WAV clips on channels, one output pin per channel, played by the shared transport (see
// MultiClipNode). Each channel is a lane in the timeline holding any number of clips, from any
// files, which are placed, trimmed, copied and pasted there. Patches with the Clip Timeline it
// replaces load as a Multi WAV with six channels (see legacy_patch).
class MultiWavGenerator : public MultiClipNode {
public:
    MultiWavGenerator();

    std::string name() const override { return "multi_wav"; }
    std::string save() const override;
    bool load(const std::string& json) override;
    bool render() override;

    // UI thread.
    WavClipArrangement& arrangement() override { return arrangement_; }
    const WavClipArrangement& arrangement() const override { return arrangement_; }
    ContainerWav& library() { return library_; }
    void sync() override;

private:
    void draw_windows(int node_id) override;
    const char* timeline_help() const override;
    void draw_lanes(Timeline& timeline) override;
    void play(float* const* outputs, int output_count, int64_t frame, size_t frames) override;

    // UI thread.
    WavClipArrangement arrangement_{kDefaultChannels};
    ContainerWav library_{kSampleRate};
    WavClipLaneEditor editor_{kSampleRate};
    uint64_t synced_revision_ = UINT64_MAX;

    ClipPlayer player_;
};
