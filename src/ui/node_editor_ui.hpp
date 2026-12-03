#pragma once

#include "graph/audio_graph.hpp"
#include "paths.hpp"
#include "ui/timeline.hpp"

#include <cstdio>
#include <set>
#include <string>

// The app's main window: the node graph (imnodes) filling the viewport, its menu bar, and the
// Timeline, Profiler and diagnostics windows, plus every module's own windows. UI thread only.

// What the editor keeps between frames, beside the graph itself.
struct NodeEditorUiState {
    char graph_path[512]{};        // the patch Load / Save use
    std::string status_message;    // the last load, save or device message, in the status bar
    bool positions_need_apply = true; // a patch was loaded: move the nodes to its positions
    bool show_diagnostics = false;
    bool show_profiler = false;
    bool show_timeline = false;
    std::set<int> hidden_from_timeline; // node ids
    Timeline timeline;

    NodeEditorUiState() {
        std::snprintf(graph_path, sizeof(graph_path), "%s", kDefaultPatchPath);
    }
};

// Creates and destroys the imnodes context; around every node_editor_draw().
void node_editor_init();
void node_editor_shutdown();
// Draws everything for one frame and applies the user's edits to the graph.
void node_editor_draw(AudioGraph& graph, NodeEditorUiState& state);
// Hands the graph's current wiring to the audio thread, dropping links whose pins are gone.
void node_editor_publish(AudioGraph& graph);
// Loads a patch and applies its device choices. Success is reported in state.status_message;
// a failure goes to the message box and leaves the graph untouched.
bool node_editor_load(AudioGraph& graph, NodeEditorUiState& state, const std::string& path);
