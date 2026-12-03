#pragma once

#include <memory>
#include <string>

namespace ImGui {
class FileBrowser;
}

// Opens the browser in the directory of path_hint, or with its file name typed in when
// enter_filename is set (for saving).
void open_browser_near_path(ImGui::FileBrowser& browser, const char* path_hint,
                            bool enter_filename = false);

// Picks a file to open in the ImGui file browser. The owner calls poll() every frame while
// drawing.
class FilePicker {
public:
    // extension, such as ".wav", filters the files shown, in either case.
    FilePicker(const char* title, const char* extension);
    ~FilePicker();

    // Shows the browser in current_path's directory.
    void open(const std::string& current_path);
    // The picked path, once; empty otherwise.
    std::string poll();

private:
    std::string title_;
    std::string extension_;
    std::unique_ptr<ImGui::FileBrowser> browser_; // created on first open; it scans a directory
};
