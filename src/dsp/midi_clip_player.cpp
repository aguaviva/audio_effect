#include "midi_clip_player.hpp"

#include "dsp/module.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

MidiSynthRack::MidiSynthRack(const std::string& soundfont_path, int channels,
                             float sample_rate, std::string& error) {
    voices_.resize(static_cast<size_t>(std::clamp(channels, 1, MidiClipArrangement::kMaxChannels)));
    for (Voice& voice : voices_) {
        voice.settings = new_fluid_settings();
        if (!voice.settings) {
            error = "FluidSynth could not create settings.";
            return;
        }
        fluid_settings_t* settings = voice.settings;
        if (fluid_settings_setnum(settings, "synth.sample-rate", sample_rate) != FLUID_OK ||
            fluid_settings_setnum(settings, "synth.gain", 0.6) != FLUID_OK ||
            fluid_settings_setint(settings, "synth.reverb.active", 0) != FLUID_OK ||
            fluid_settings_setint(settings, "synth.chorus.active", 0) != FLUID_OK) {
            error = "FluidSynth rejected its audio settings.";
            return;
        }
        voice.synth = new_fluid_synth(settings);
        if (!voice.synth) {
            error = "FluidSynth could not create a synthesizer.";
            return;
        }
        const int soundfont_id =
            fluid_synth_sfload(voice.synth, soundfont_path.c_str(), 1);
        if (soundfont_id < 0) {
            error = "FluidSynth could not load the SoundFont.";
            return;
        }
        voice.soundfont_id = soundfont_id;
    }
}

MidiSynthRack::~MidiSynthRack() {
    for (Voice& voice : voices_) {
        if (voice.synth) {
            delete_fluid_synth(voice.synth);
        }
        if (voice.settings) {
            delete_fluid_settings(voice.settings);
        }
    }
}

int MidiSynthRack::channel_count() const { return static_cast<int>(voices_.size()); }

void MidiClipPlayer::publish_schedule(MidiClipSchedule schedule) {
    schedule.generation = ++next_schedule_generation_;
    schedule_handoff_.publish(
        std::make_unique<const MidiClipSchedule>(std::move(schedule)));
}

void MidiClipPlayer::publish_rack(std::unique_ptr<MidiSynthRack> rack) {
    if (rack) {
        rack->generation_ = ++next_rack_generation_;
    } else {
        ++next_rack_generation_;
    }
    rack_handoff_.publish(std::move(rack));
}

void MidiClipPlayer::collect() {
    schedule_handoff_.collect();
    rack_handoff_.collect();
}

void MidiClipPlayer::reset_voice(MidiSynthRack::Voice& voice, int program,
                                 const MidiClipSchedule& schedule, size_t channel,
                                 double beat) {
    fluid_synth_t* synth = voice.synth;
    fluid_synth_system_reset(synth);
    fluid_synth_program_select(synth, 0, voice.soundfont_id, 0,
                               static_cast<int>(std::clamp(program, 0, 127)));
    voice.active_notes.fill(0);
    const auto& spans = schedule.spans[channel];
    std::array<int, 128> velocities{};
    for (const MidiClipSchedule::NoteSpan& span : spans) {
        if (span.start <= beat && beat < span.end) {
            ++voice.active_notes[static_cast<size_t>(span.pitch)];
            velocities[static_cast<size_t>(span.pitch)] =
                std::max(velocities[static_cast<size_t>(span.pitch)], span.velocity);
        }
    }
    for (size_t pitch = 0; pitch < voice.active_notes.size(); ++pitch) {
        if (voice.active_notes[pitch] > 0) {
            fluid_synth_noteon(synth, 0, static_cast<int>(pitch), velocities[pitch]);
        }
    }
}

void MidiClipPlayer::render_voice(MidiSynthRack::Voice& voice, float* output, size_t offset,
                                  size_t frames) {
    fluid_synth_t* synth = voice.synth;
    size_t rendered = 0;
    while (rendered < frames) {
        const size_t count = std::min(frames - rendered, voice.left.size());
        fluid_synth_write_float(synth, static_cast<int>(count), voice.left.data(), 0, 1,
                                voice.right.data(), 0, 1);
        if (output) {
            for (size_t i = 0; i < count; ++i) {
                output[2 * (offset + rendered + i)] = voice.left[i];
                output[2 * (offset + rendered + i) + 1] = voice.right[i];
            }
        }
        rendered += count;
    }
}

void MidiClipPlayer::render(float* const* outputs, int output_count, int64_t frame,
                            size_t frames) {
    for (int channel = 0; channel < output_count; ++channel) {
        if (outputs[channel]) {
            std::fill(outputs[channel], outputs[channel] + 2 * frames, 0.0f);
        }
    }
    const MidiClipSchedule* schedule = schedule_handoff_.acquire();
    MidiSynthRack* rack = rack_handoff_.acquire();
    if (!schedule || !rack) {
        return;
    }
    const bool reset = schedule->generation != active_schedule_generation_ ||
                       rack->generation_ != active_rack_generation_ || frame != next_frame_;
    active_schedule_generation_ = schedule->generation;
    active_rack_generation_ = rack->generation_;

    const double start_seconds = static_cast<double>(frame) / kSampleRate;
    const double end_seconds = static_cast<double>(frame + static_cast<int64_t>(frames)) /
                               kSampleRate;
    const double start_beat = schedule->grid.beat_at_seconds(start_seconds);
    const double end_beat = schedule->grid.beat_at_seconds(end_seconds);
    const int channels = std::min({output_count, rack->channel_count(),
                                   static_cast<int>(schedule->events.size())});

    for (int channel = 0; channel < channels; ++channel) {
        MidiSynthRack::Voice& voice = rack->voices_[static_cast<size_t>(channel)];
        if (reset) {
            reset_voice(voice, schedule->programs[static_cast<size_t>(channel)], *schedule,
                        static_cast<size_t>(channel), start_beat);
        }

        const auto& events = schedule->events[static_cast<size_t>(channel)];
        auto event = reset
                         ? std::upper_bound(events.begin(), events.end(), start_beat,
                                            [](double beat, const MidiClipSchedule::Event& e) {
                                                return beat < e.beat;
                                            })
                         : std::lower_bound(events.begin(), events.end(), start_beat,
                                            [](const MidiClipSchedule::Event& e, double beat) {
                                                return e.beat < beat;
                                            });
        size_t cursor = 0;
        while (event != events.end() && event->beat < end_beat) {
            const int64_t event_frame = static_cast<int64_t>(
                std::llround(schedule->grid.seconds_at_beat(event->beat) * kSampleRate));
            const size_t at = static_cast<size_t>(std::clamp<int64_t>(
                event_frame - frame, static_cast<int64_t>(cursor),
                static_cast<int64_t>(frames)));
            render_voice(voice, outputs[channel], cursor, at - cursor);
            cursor = at;

            unsigned& active = voice.active_notes[static_cast<size_t>(event->pitch)];
            if (event->note_on) {
                if (active == 0) {
                    fluid_synth_noteon(voice.synth, 0, event->pitch, event->velocity);
                }
                ++active;
            } else if (active > 0 && --active == 0) {
                fluid_synth_noteoff(voice.synth, 0, event->pitch);
            }
            ++event;
        }
        render_voice(voice, outputs[channel], cursor, frames - cursor);
    }
    next_frame_ = frame + static_cast<int64_t>(frames);
}
