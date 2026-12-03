#pragma once

#include "dsp/midi_clip_player.hpp"
#include "model/clip_arrangement_midi.hpp"
#include "nodes/multi_clip_node.hpp"
#include "ui/file_picker.hpp"
#include "ui/clip_lane_editor_midi.hpp"

#include <string>

// MIDI clips on channels, one output pin per channel, played by the shared transport through
// a SoundFont (see MultiClipNode). Each channel is a lane in the timeline; clips are pasted
// there from a MIDI node's tracks, arranged and trimmed, and double-clicked to edit their
// notes in a piano roll. Clips are positioned in ticks, so they follow the song's tempo.
class MultiMidiGenerator : public MultiClipNode {
public:
    MultiMidiGenerator();

    std::string name() const override { return "multi_midi"; }
    std::string save() const override;
    bool load(const std::string& json) override;
    bool render() override;

    MidiClipArrangement& arrangement() override { return arrangement_; }
    const MidiClipArrangement& arrangement() const override { return arrangement_; }
    const std::string& soundfont_path() const { return soundfont_path_; }
    const std::string& error() const { return error_; }
    // False, with error() set and the SoundFont unchanged, when path does not load.
    bool set_soundfont(const std::string& path);
    void sync() override;

private:
    // Hands the player a synth (FluidMidiSynth) per channel for soundfont_path_, or no synths
    // without one.
    // False, with error_ set and the player's synths unchanged, when the SoundFont does not
    // load.
    bool rebuild_rack();

    void channel_count_changed() override;
    void draw_windows(int node_id) override;
    const char* timeline_help() const override;
    void draw_lanes(Timeline& timeline) override;
    void play(float* const* outputs, int output_count, int64_t frame, size_t frames) override;

    MidiClipArrangement arrangement_{kDefaultChannels};
    MidiClipLaneEditor editor_;
    FilePicker soundfont_picker_{"Load SoundFont", ".sf2"};
    std::string soundfont_path_;
    std::string error_;
    TempoGrid synced_grid_;
    bool has_synced_grid_ = false;
    uint64_t synced_revision_ = UINT64_MAX;
    MidiClipPlayer player_;
};
