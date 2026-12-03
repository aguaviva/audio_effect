#pragma once

#include "imgui.h"
#include "model/tempo_grid.hpp"

#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

namespace audio_effect {

// A note in a piano roll, in beats of the song.
struct Note {
    int id = 0;            // unique within its roll, given by AddNote
    int pitch = 60;        // MIDI note number
    float startBeat = 0.0f;
    float duration = 1.0f; // beats
    int velocity = 100;
    bool selected = false;
    // Kept from an imported file so the note plays back as it was written: its MIDI channel,
    // and how it ended (a note-off, 0x80, or a note-on with velocity 0) with what velocity.
    int channel = 0;
    int end_status = 0x80;
    int end_velocity = 0;
};

using PianoRollNote = Note;

// An ImGui piano roll: a keyboard on the left, a two-row ruler (bars and seconds) on top and
// the notes on a grid. Click empty grid to add a note, double-click a note to delete it, drag
// a note to move it or its right edge to resize it, Ctrl+click to add to the selection, drag
// empty grid to select, and Delete / Ctrl+C / X / V / D / A for the selection. The wheel scrolls through the pitches, Shift+wheel in time, Ctrl+wheel zooms,
// and the middle button pans. Pressing the ruler seeks (see Seeked()). The owner calls Render()
// every frame and keeps the tempo, grid and playhead current through the setters below.
class PianoRollEditor {
public:
    // Returns the new note's id; reported to the note edit callback as an insert.
    int AddNote(int pitch, float startBeat, float duration, int velocity = 100, int channel = 0,
                int endStatus = 0x80, int endVelocity = 0);
    const std::vector<PianoRollNote>& GetNotes() const { return notes_; }
    // Removes every note without reporting them to the note edit callback.
    void ClearNotes();

    // Beat being played, drawn as a line over the grid; negative hides it.
    void SetPlayheadSeconds(float seconds) { playhead_seconds_ = seconds; }
    float GetPlayheadSeconds() const { return playhead_seconds_; }
    // While the playhead moves, scroll so it stays in view.
    void SetFollowPlayhead(bool follow) { follow_playhead_ = follow; }
    // Where the ruler was pressed or dragged to in the last Render, in seconds.
    bool Seeked(float* seconds) const {
        if (seeked_) {
            *seconds = seek_seconds_;
        }
        return seeked_;
    }
    // On the next Render, scroll to the start and center the notes' pitch range.
    void FrameNotes() { frame_pending_ = true; }

    // Called with (pitch, true) when a key on the keyboard is pressed and (pitch, false) when
    // it is released, to audition it.
    void SetPitchCallback(std::function<void(int, bool)> callback);
    // Called for every edit made in the roll: (note, true) for a note added and (note, false)
    // for one removed. A moved or resized note is reported as its old self removed, then its
    // new self added.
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

    // One tempo for the whole roll.
    void SetTempo(float bpm);
    float GetTempo() const;
    // Tempo changes, for the seconds ruler; replaces SetTempo's tempo.
    void SetTempoMap(std::vector<TempoGridChange> changes);
    // Through the tempo map.
    float SecondsAtBeat(float beat) const;
    float BeatAtSeconds(float seconds) const;
    // Fit and constrain the view to a range in global song beats; unset for an unbounded roll.
    void SetBeatRange(float start, float end);
    void ClearBeatRange();
    // Bar lines and the ruler's bar numbers.
    void SetTimeSignature(int numerator, int denominator);
    float GetBeatsPerBar() const { return beats_per_bar_; }
    // Grid lines and snapping, in divisions of a beat.
    void SetGridDivision(int divisionsPerBeat);
    // The keys shown, as MIDI note numbers; A0 to C8 unless set.
    void SetPitchRange(int low, int high);

    // Draws the roll and handles its input. A size of 0 fills the available space; the roll is
    // never taller than its keyboard.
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
    int low_pitch_ = 21; // A0, the piano's lowest key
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
    bool seeked_ = false;
    float seek_seconds_ = 0.0f;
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
