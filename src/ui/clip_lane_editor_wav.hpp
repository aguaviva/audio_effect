#pragma once

#include "model/clip_timebase.hpp"
#include "ui/clip_lane_editor.hpp"
#include "ui/file_picker.hpp"

#include <cstdint>

class WavClipArrangement;
class ContainerWav;

// Lanes of WAV clips, positioned in frames: right-click a lane to load a WAV there, or use a
// lane header's Load... button to add one after its last clip. Each header shows the lane's
// file, its clip count, or the error of a clip whose file is missing.
class WavClipLaneEditor : public ClipLaneEditor {
public:
    explicit WavClipLaneEditor(uint32_t sample_rate)
        : ClipLaneEditor("lane", "##clip_menu"), sample_rate_(sample_rate),
          frames_(sample_rate) {}

    // The lanes, as tracks of the timeline, between its Begin() and End().
    void draw(Timeline& timeline, WavClipArrangement& arrangement);
    // Adds the file picked in the dialog, which outlives the timeline window; every frame.
    void poll(WavClipArrangement& arrangement, ContainerWav& library);

private:
    const ClipTimebase& timebase() const override { return frames_; }
    void draw_header(ClipArrangement& arrangement, int channel) override;
    void draw_clip(Timeline& timeline, const ClipArrangement& arrangement, int channel,
                   int index, int64_t start, const Look& look) override;
    void menu_header(ClipArrangement& arrangement, int channel, int index, int64_t at) override;
    void open_picker(const WavClipArrangement& arrangement, int channel, int64_t frame);

    uint32_t sample_rate_;
    FrameTimebase frames_;
    FilePicker picker_{"Load WAV", ".wav"};
    int load_channel_ = 0; // where a picked file goes
    int64_t load_frame_ = 0;
};
