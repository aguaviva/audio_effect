#pragma once

#include "model/clip_snap.hpp"

#include <cstdint>

class ClipArrangement;
class ClipTimebase;
class Timeline;

// Edits a ClipArrangement as timeline lanes, one per channel: drag a clip to move it between
// lanes or its edges to trim it, right-click a lane for its menu, and Ctrl+C / X / V / D,
// Delete as in the piano roll. Every edit snaps to the song's grid; copies go to the shared
// clip_clipboard. Subclasses draw the clips; the arrangement they are given is always of
// their kind.
class ClipLaneEditor {
public:
    virtual ~ClipLaneEditor() = default;

protected:
    enum class Grab { None, Body, Start, End };
    struct Look {
        bool selected = false;
        bool dragged = false; // moved or trimmed
        bool preview = false; // where a moved clip would land
    };

    // track_prefix names the timeline tracks, menu_id the context menu; unique per kind.
    ClipLaneEditor(const char* track_prefix, const char* menu_id)
        : track_prefix_(track_prefix), menu_id_(menu_id) {}

    // Every lane with its clips, and the edits made in them this frame; for the subclasses'
    // draw(), between the timeline's Begin() and End().
    void draw_lanes(Timeline& timeline, ClipArrangement& arrangement);

    // Converts the arrangement's positions (frames, ticks) to seconds on screen and back.
    virtual const ClipTimebase& timebase() const = 0;
    // The rest of the lane's header, after "Channel N".
    virtual void draw_header(ClipArrangement& arrangement, int channel) = 0;
    // The clip at (channel, index), drawn at start rather than where it is.
    virtual void draw_clip(Timeline& timeline, const ClipArrangement& arrangement, int channel,
                           int index, int64_t start, const Look& look) = 0;
    // The top of the context menu: what it was opened on and the items only this kind has.
    // index is -1 off a clip; at is the snapped position.
    virtual void menu_header(ClipArrangement& arrangement, int channel, int index,
                             int64_t at) = 0;
    // A double-click on the clip; true when it took the gesture over from dragging.
    virtual bool open_clip(ClipArrangement&, int /*channel*/, int /*index*/) { return false; }
    // Before the clip is removed, and after one is moved.
    virtual void clip_removed(int /*channel*/, int /*index*/) {}
    virtual void clip_moved(int /*from_channel*/, int /*from_index*/, int /*to_channel*/,
                            int /*to_index*/) {}

    ClipSnap snap(const ClipArrangement& arrangement, double seconds_per_pixel) const;
    void select(int channel, int index);
    bool has_selection(const ClipArrangement& arrangement) const;

    int selected_channel_ = -1;
    int selected_ = -1;

private:
    struct Hit {
        int index = -1;
        Grab part = Grab::None;
    };

    Hit hit_test(const ClipArrangement& arrangement, int channel, double seconds,
                 double seconds_per_pixel) const;
    bool dragged_clip_valid(const ClipArrangement& arrangement) const;
    void remove(ClipArrangement& arrangement, int channel, int index);
    static bool can_paste(const ClipArrangement& arrangement);
    // The clipboard's clip at position (snapped); its index, or -1.
    int paste(ClipArrangement& arrangement, int channel, int64_t position,
              double seconds_per_pixel);
    void handle_keys(const Timeline& timeline, ClipArrangement& arrangement, int hovered);
    void context_menu(ClipArrangement& arrangement);

    const char* track_prefix_;
    const char* menu_id_;
    Grab dragging_ = Grab::None;
    int drag_channel_ = -1;
    int drag_index_ = -1;
    int64_t grab_ = 0; // mouse position less the grabbed start or edge
    int preview_channel_ = -1;
    int64_t preview_start_ = 0;
    bool open_menu_ = false;
    int menu_channel_ = 0;
    int64_t menu_position_ = 0;
    int menu_clip_ = -1;
    double menu_seconds_per_pixel_ = 0.05;
};
