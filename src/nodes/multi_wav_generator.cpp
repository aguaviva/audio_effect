#include "multi_wav_generator.hpp"

#include "dsp/module_json.hpp"
#include "imgui.h"

namespace {

constexpr const char* kPrefix = "channel"; // "channelN_clips" in the JSON

} // namespace

MultiWavGenerator::MultiWavGenerator() { sync(); }

void MultiWavGenerator::sync() {
    player_.collect();
    if (arrangement_.revision() == synced_revision_) {
        return;
    }
    synced_revision_ = arrangement_.revision();
    ClipSchedule schedule;
    schedule.channels.resize(static_cast<size_t>(arrangement_.channel_count()));
    for (int ch = 0; ch < arrangement_.channel_count(); ++ch) {
        for (int i = 0; i < arrangement_.clip_count(ch); ++i) {
            const ArrangedWavClip& c = arrangement_.clip(ch, i);
            if (c.frames() > 0) {
                schedule.channels[ch].push_back({c.wav, c.start, c.offset, c.frames()});
            }
        }
    }
    player_.publish(std::move(schedule));
}

std::string MultiWavGenerator::save() const {
    std::string out = "{";
    module_json::write_int(out, "channels", arrangement_.channel_count());
    arrangement_.save_members(out, kPrefix);
    out += '}';
    return out;
}

bool MultiWavGenerator::load(const std::string& json) {
    int channels = arrangement_.channel_count();
    module_json::read(json, "channels", channels);
    set_channel_count(channels);
    arrangement_.load_members(json, kPrefix, library_);
    sync();
    return true;
}

bool MultiWavGenerator::render() {
    const bool changed = render_channel_controls();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x);
    ImGui::TextDisabled("Right-click a lane in View > Timeline to load a WAV");
    ImGui::PopTextWrapPos();
    return changed;
}

void MultiWavGenerator::draw_windows(int /*node_id*/) { editor_.poll(arrangement_, library_); }

const char* MultiWavGenerator::timeline_help() const {
    return "Drag a waveform between lanes to move it or its edges to trim it; it snaps to the "
           "grid and to other clips.\nRight-click a lane to load a WAV there or "
           "paste.\nCtrl+C / X / V / D copy, cut, paste at the mouse and duplicate; "
           "Delete removes.";
}

void MultiWavGenerator::draw_lanes(Timeline& timeline) { editor_.draw(timeline, arrangement_); }

void MultiWavGenerator::play(float* const* outputs, int output_count, int64_t frame,
                             size_t frames) {
    player_.render(outputs, output_count, frame, frames);
}
