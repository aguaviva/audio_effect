#pragma once

#include "dsp/midi_clip_player.hpp"
#include "dsp/module.hpp"
#include "model/midi_clip_arrangement.hpp"
#include "ui/file_picker.hpp"
#include "ui/midi_clip_lane_editor.hpp"

#include <atomic>
#include <string>

class MultiMidiGenerator : public Module {
public:
    static constexpr int kDefaultChannels = MidiClipArrangement::kDefaultChannels;
    static constexpr int kMaxChannels = MidiClipArrangement::kMaxChannels;

    MultiMidiGenerator();

    std::string name() const override { return "multi_midi"; }
    void get_inputs(int* count, const char* const** str) const override;
    void get_outputs(int* count, const char* const** str) const override;
    std::string save() const override;
    bool load(const std::string& json) override;
    bool render() override;
    void render_window() override;
    bool render_timeline(Timeline& timeline, const char* title) override;
    void process(const float* const* inputs, int input_count, size_t sample_count,
                 float sample_rate) override;
    bool needs_control_lock() const override { return false; }

    int channel_count() const { return arrangement_.channel_count(); }
    void set_channel_count(int channels);
    MidiClipArrangement& arrangement() { return arrangement_; }
    const MidiClipArrangement& arrangement() const { return arrangement_; }
    const std::string& soundfont_path() const { return soundfont_path_; }
    const std::string& error() const { return error_; }
    bool set_soundfont(const std::string& path);

private:
    void sync();

    MidiClipArrangement arrangement_;
    MidiClipLaneEditor editor_;
    FilePicker soundfont_picker_{"Load SoundFont", ".sf2"};
    std::string soundfont_path_;
    std::string error_;
    TempoGrid synced_grid_;
    bool has_synced_grid_ = false;
    uint64_t synced_revision_ = UINT64_MAX;
    MidiClipPlayer player_;
    std::atomic<int> outputs_;
};
