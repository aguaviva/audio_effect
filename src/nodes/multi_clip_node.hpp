#pragma once

#include "dsp/module.hpp"
#include "model/clip_arrangement.hpp"

#include <atomic>
#include <cstdint>

// What the Multi WAV and Multi MIDI nodes share: a ClipArrangement of channels, each a lane in
// the timeline and an output pin ("ch N"), played by the shared transport. This base gives
// them their pins, the Channels control, the timeline section and the audio-thread process();
// each node holds its own kind of arrangement, editor and player, and fills in the hooks.
//
// Lock-free: the UI edits the arrangement and hands the audio thread a copy of it in sync(),
// so the graph never takes the module's control mutex. Links from the pins of removed
// channels are dropped by the graph (see AudioGraph::drop_stale_links()).
class MultiClipNode : public Module {
public:
    static constexpr int kDefaultChannels = ClipArrangement::kDefaultChannels;
    static constexpr int kMaxChannels = ClipArrangement::kMaxChannels;
    static_assert(kMaxChannels <= kMaxOutputs, "one output pin per channel");

    MultiClipNode() : outputs_(kDefaultChannels) {}

    void get_inputs(int* count, const char* const** str) const override;
    void get_outputs(int* count, const char* const** str) const override;
    void render_window(int node_id) final;
    bool render_timeline(Timeline& timeline, const char* title) final;
    void process(const float* const* inputs, int input_count, size_t sample_count,
                 float sample_rate) final;
    bool needs_control_lock() const override { return false; }

    // UI thread.
    virtual ClipArrangement& arrangement() = 0;
    virtual const ClipArrangement& arrangement() const = 0;
    int channel_count() const { return arrangement().channel_count(); }
    // Clamped to 1..kMaxChannels; removing channels drops their clips.
    void set_channel_count(int channels);
    // Hands the audio thread the arrangement if it changed since; call after editing it.
    virtual void sync() = 0;

protected:
    // The transport controls and the Channels input, for the top of render(); whether the
    // channel count changed.
    bool render_channel_controls();
    // Tells the audio thread the arrangement's channel count; after replacing the arrangement.
    void update_outputs();

    // After the channel count changed, before sync().
    virtual void channel_count_changed() {}
    // The node's windows, every frame; sync() follows.
    virtual void draw_windows(int /*node_id*/) {}
    // The tooltip of the timeline section's title.
    virtual const char* timeline_help() const = 0;
    // The lanes, between the timeline's Begin() and End(); sync() follows.
    virtual void draw_lanes(Timeline& timeline) = 0;
    // Audio thread: renders frames of every channel from frame on, while the transport plays.
    // outputs has one buffer per pin, null where nothing is linked.
    virtual void play(float* const* outputs, int output_count, int64_t frame,
                      size_t frames) = 0;

private:
    std::atomic<int> outputs_; // the channel count, read by the audio thread
};
