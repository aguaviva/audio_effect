#pragma once

#include "model/clip_arrangement_midi.hpp"
#include "ui/piano_roll.hpp"

#include <unordered_map>

class Timeline;

class MidiClipLaneEditor {
public:
    void draw(Timeline& timeline, MidiClipArrangement& arrangement);
    void render_window(MidiClipArrangement& arrangement);
    void close_piano_roll();

private:
    enum class Grab { None, Body, Start, End };
    struct Hit {
        int index = -1;
        Grab part = Grab::None;
    };

    Hit hit_test(const MidiClipArrangement& arrangement, int channel, double beat,
                 double seconds_per_pixel) const;
    void select(int channel, int index);
    bool has_selection(const MidiClipArrangement& arrangement) const;
    double snap_edge(const MidiClipArrangement& arrangement, double beat,
                     double seconds_per_pixel, int channel = -1, int index = -1) const;
    double snap_start(const MidiClipArrangement& arrangement, double beat, double length,
                      double seconds_per_pixel, int channel = -1, int index = -1) const;
    int paste(MidiClipArrangement& arrangement, int channel, double beat,
              double seconds_per_pixel);
    void open_piano_roll(MidiClipArrangement& arrangement, int channel, int clip);
    void clip_removed(int channel, int clip);
    void clip_moved(int source_channel, int source_clip, int target_channel, int target_clip);
    void handle_keys(const Timeline& timeline, MidiClipArrangement& arrangement, int hovered);
    void context_menu(MidiClipArrangement& arrangement);

    audio_effect::PianoRollEditor piano_roll_;
    MidiClipArrangement* editing_arrangement_ = nullptr;
    std::unordered_map<int, MidiClipNote> source_notes_by_id_;
    int editing_channel_ = -1;
    int editing_clip_ = -1;
    double editing_clip_start_ = -1.0;
    double editing_clip_offset_ = 0.0;
    bool piano_roll_open_ = false;
    int selected_channel_ = -1;
    int selected_ = -1;
    Grab dragging_ = Grab::None;
    int drag_channel_ = -1;
    int drag_index_ = -1;
    double grab_beat_ = 0.0;
    int preview_channel_ = -1;
    double preview_start_ = 0.0;
    bool open_menu_ = false;
    int menu_channel_ = 0;
    double menu_beat_ = 0.0;
    int menu_clip_ = -1;
    double menu_seconds_per_pixel_ = 0.05;
};
