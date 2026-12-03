#pragma once

#include "model/clip_arrangement_midi.hpp"
#include "model/clip_timebase.hpp"
#include "model/tempo_grid.hpp"
#include "ui/clip_lane_editor.hpp"
#include "ui/piano_roll.hpp"

#include <memory>
#include <unordered_map>
#include <vector>

// Lanes of MIDI clips, positioned in ticks: right-click a lane for a new clip, double-click
// one for its piano roll. Any number of piano rolls can be open, one per clip, each with the
// clip's instrument on top; edits in a roll go straight into the arrangement. A clip's box
// shows its notes, lit while the playhead is in them, and an open roll's notes as they are
// being edited.
class MidiClipLaneEditor : public ClipLaneEditor {
public:
    MidiClipLaneEditor() : ClipLaneEditor("midi_lane", "##midi_clip_menu"), ticks_(song_grid()) {}

    // The lanes, as tracks of the timeline, between its Begin() and End().
    void draw(Timeline& timeline, MidiClipArrangement& arrangement);
    // The open piano rolls' windows; every frame. node_id names them, so ImGui puts each back
    // where it was.
    void render_window(MidiClipArrangement& arrangement, int node_id);
    // For when the arrangement is replaced, as by loading a patch.
    void close_piano_rolls();

private:
    const ClipTimebase& timebase() const override { return ticks_; }
    void draw_header(ClipArrangement& arrangement, int channel) override;
    void draw_clip(Timeline& timeline, const ClipArrangement& arrangement, int channel,
                   int index, int64_t start, const Look& look) override;
    void menu_header(ClipArrangement& arrangement, int channel, int index, int64_t at) override;
    bool open_clip(ClipArrangement& arrangement, int channel, int index) override;
    void clip_removed(int channel, int clip) override;
    void clip_moved(int source_channel, int source_clip, int target_channel,
                    int target_clip) override;

    struct PianoRoll {
        audio_effect::PianoRollEditor roll;
        std::unordered_map<int, MidiClipNote> source_notes_by_id;
        int channel = -1;
        int clip = -1;
        // Where the roll's notes were laid out from; a trim or move lays them out again.
        int64_t clip_start = -1;
        int64_t clip_offset = 0;
        int slot = 0; // names the window, so a reopened roll comes back where one was
        bool open = true;
        bool focus = true;
    };

    PianoRoll* find_piano_roll(int channel, int clip);
    void open_piano_roll(MidiClipArrangement& arrangement, int channel, int clip);
    void load_piano_roll(PianoRoll& piano);

    TickTimebase ticks_;
    MidiClipArrangement* arrangement_ = nullptr; // the one the piano rolls edit
    // Pointers, as each roll's edit callback holds its own.
    std::vector<std::unique_ptr<PianoRoll>> piano_rolls_;
};
