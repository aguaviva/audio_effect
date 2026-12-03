#include "midi_clip_player.hpp"

#include "dsp/module.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

MidiSynthRack::MidiSynthRack(std::vector<std::unique_ptr<MidiSynth>> synths) {
    voices_.resize(synths.size());
    for (size_t i = 0; i < synths.size(); ++i) {
        voices_[i].synth = std::move(synths[i]);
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

void MidiClipPlayer::reset_voice(MidiSynthRack::Voice& voice, const MidiClipSchedule& schedule,
                                 size_t channel, double beat) {
    MidiSynth& synth = *voice.synth;
    synth.reset();
    const std::vector<int>& programs = schedule.programs[channel];
    for (size_t midi_channel = 0; midi_channel < programs.size(); ++midi_channel) {
        if (programs[midi_channel] >= 0) {
            synth.program_change(static_cast<int>(midi_channel), programs[midi_channel]);
        }
    }
    for (auto& notes : voice.active_notes) {
        notes.fill(0);
    }
    std::array<std::array<int, 128>, MidiClipSchedule::kMidiChannels> velocities{};
    for (const MidiClipSchedule::NoteSpan& span : schedule.spans[channel]) {
        if (span.start <= beat && beat < span.end) {
            const size_t ch = static_cast<size_t>(span.midi_channel);
            const size_t pitch = static_cast<size_t>(span.pitch);
            ++voice.active_notes[ch][pitch];
            velocities[ch][pitch] = std::max(velocities[ch][pitch], span.velocity);
        }
    }
    for (size_t ch = 0; ch < voice.active_notes.size(); ++ch) {
        for (size_t pitch = 0; pitch < voice.active_notes[ch].size(); ++pitch) {
            if (voice.active_notes[ch][pitch] > 0) {
                synth.note_on(static_cast<int>(ch), static_cast<int>(pitch),
                              velocities[ch][pitch]);
            }
        }
    }
}

void MidiClipPlayer::render_voice(MidiSynthRack::Voice& voice, float* output, size_t offset,
                                  size_t frames) {
    size_t rendered = 0;
    while (rendered < frames) {
        const size_t count = std::min(frames - rendered, voice.left.size());
        voice.synth->render(voice.left.data(), voice.right.data(), count);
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
            reset_voice(voice, *schedule, static_cast<size_t>(channel), start_beat);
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

            unsigned& active = voice.active_notes[static_cast<size_t>(event->midi_channel)]
                                                 [static_cast<size_t>(event->pitch)];
            if (event->note_on) {
                if (active == 0) {
                    voice.synth->note_on(event->midi_channel, event->pitch, event->velocity);
                }
                ++active;
            } else if (active > 0 && --active == 0) {
                voice.synth->note_off(event->midi_channel, event->pitch);
            }
            ++event;
        }
        render_voice(voice, outputs[channel], cursor, frames - cursor);
    }
    next_frame_ = frame + static_cast<int64_t>(frames);
}
