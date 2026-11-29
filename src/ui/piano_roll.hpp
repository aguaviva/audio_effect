#pragma once

#include "imgui.h"
#include "model/tempo_grid.hpp"

#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

namespace audio_effect {

struct Note {
    int id = 0;
    int pitch = 60;
    float startBeat = 0.0f;
    float duration = 1.0f;
    int velocity = 100;
    bool selected = false;
    int channel = 0;
    int end_status = 0x80;
    int end_velocity = 0;
};

using PianoRollNote = Note;

class PianoRollEditor {
public:
    int AddNote(int pitch, float startBeat, float duration, int velocity = 100, int channel = 0,
                int endStatus = 0x80, int endVelocity = 0);
    const std::vector<PianoRollNote>& GetNotes() const { return notes_; }
    void ClearNotes();

    // Beat being played, drawn as a line over the grid; negative hides it.
    void SetPlayheadSeconds(float seconds) { playhead_seconds_ = seconds; }
    float GetPlayheadSeconds() const { return playhead_seconds_; }
    // While the playhead moves, scroll so it stays in view.
    void SetFollowPlayhead(bool follow) { follow_playhead_ = follow; }
    // On the next Render, scroll to the start and center the notes' pitch range.
    void FrameNotes() { frame_pending_ = true; }

    void SetPitchCallback(std::function<void(int, bool)> callback);
    void SetNoteEditCallback(std::function<void(const PianoRollNote&, bool)> callback) {
        note_edit_callback_ = std::move(callback);
    }
    void DeleteNote(int noteId);
    void SelectAll();
    void ClearSelection();
    void DeleteSelectedNotes();

    // The clipboard is shared by every piano roll, so notes can be copied between tracks.
    void CopySelection();
    void CutSelection();
    // Pastes the clipboard with its earliest note at beat; the pasted notes become the selection.
    void Paste(float beat);
    // Copies the selection to just after itself, rounded up to the grid, and selects the copy.
    void DuplicateSelection();

    void SetTempo(float bpm);
    float GetTempo() const;
    // Tempo changes, for the seconds ruler; replaces SetTempo's tempo.
    void SetTempoMap(std::vector<TempoGridChange> changes);
    float SecondsAtBeat(float beat) const;
    float BeatAtSeconds(float seconds) const;
    // Fit and constrain the view to a range in global song beats; unset for an unbounded roll.
    void SetBeatRange(float start, float end);
    void ClearBeatRange();
    void SetTimeSignature(int numerator, int denominator);
    float GetBeatsPerBar() const { return beats_per_bar_; }
    void SetGridDivision(int divisionsPerBeat);
    void SetPitchRange(int low, int high);

    void Render(const char* id = "Piano Roll", ImVec2 size = ImVec2(0.0f, 320.0f));

private:
    struct NoteBounds {
        float left;
        float top;
        float right;
        float bottom;
    };

    float MaxBeat() const;
    float MinBeat() const;
    float BeatAt(float x, const ImVec2& origin) const;
    float TimeToPixels(float seconds) const;
    float ScreenXAtSeconds(float seconds, float origin_x) const;
    float ScreenXAtBeat(float beat, float origin_x) const;
    NoteBounds Bounds(const PianoRollNote& note, const ImVec2& origin) const;
    float SnapToRange(float beat) const;
    void ClampScrollX(float width);
    void ClampScrollY(float height);
    int PitchAt(float y, const ImVec2& origin) const;
    float Snap(float beat) const;
    PianoRollNote* HitNote(float x, float y, const ImVec2& origin);
    // Appends notes shifted by beats as the new selection.
    void AddSelected(const std::vector<PianoRollNote>& notes, float beats);

    void FrameNow(float width, float height);
    void HandleKeyboard(const ImVec2& origin, bool hovered);
    void HandleNavigation(const ImVec2& origin, const ImVec2& size, bool hovered);
    void FollowPlayhead(float width);
    void HandleEditing(const ImVec2& origin, const ImVec2& size, bool hovered);
    void DrawKeys(ImDrawList* draw, const ImVec2& origin, const ImVec2& size) const;
    void DrawGrid(ImDrawList* draw, const ImVec2& origin, const ImVec2& size) const;
    void DrawRuler(ImDrawList* draw, const ImVec2& origin, const ImVec2& size) const;

    std::vector<PianoRollNote> notes_;
    std::function<void(int, bool)> pitch_callback_;
    std::function<void(const PianoRollNote&, bool)> note_edit_callback_;
    TempoGrid tempo_; // its tempo map; the time signature and grid are below, in beats
    int next_id_ = 1;
    int low_pitch_ = 24;
    int high_pitch_ = 108;
    int drag_id_ = -1;
    int pressed_pitch_ = -1;
    float beats_per_bar_ = 4.0f;
    float grid_step_ = 0.25f;
    float pixels_per_beat_ = 80.0f;
    float row_height_ = 18.0f;
    float scroll_x_ = 0.0f;
    float scroll_y_ = 0.0f;
    float beat_range_start_ = 0.0f;
    float beat_range_end_ = 0.0f;
    bool has_beat_range_ = false;
    float playhead_seconds_ = -1.0f;
    float followed_seconds_ = -1.0f;
    bool follow_playhead_ = true;
    bool frame_pending_ = false;
    // While dragging: the grabbed note and every selected note as they were when grabbed,
    // by index in notes_.
    PianoRollNote drag_anchor_;
    std::vector<std::pair<size_t, PianoRollNote>> drag_origin_;
    float grab_beat_ = 0.0f;
    int grab_pitch_ = 0;
    bool resize_drag_ = false;
    bool dragged_ = false;
    bool marquee_ = false;
    bool panning_ = false;
    ImVec2 marquee_start_ = ImVec2(0.0f, 0.0f);
    ImVec2 drag_start_mouse_ = ImVec2(0.0f, 0.0f);
    ImVec2 pan_mouse_ = ImVec2(0.0f, 0.0f);
    float pan_scroll_x_ = 0.0f;
    float pan_scroll_y_ = 0.0f;
};

} // namespace audio_effect
