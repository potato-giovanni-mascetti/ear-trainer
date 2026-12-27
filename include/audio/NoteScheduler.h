#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <queue>
#include <span>
#include <vector>

#include "audio/synth.h"

// Starts and stops notes on a synth at the right sample. Its clock is the
// number of frames rendered so far, so it only advances in render().
//
// Not thread-safe: the caller must hold a lock around every call.
class NoteScheduler {
public:
    // Plays a note from startFrame until endFrame. Both are absolute positions
    // on this scheduler's clock (see currentFrame()). note must be 0-127.
    // Ignored if the note would have no length. If the same note is already
    // sounding when this one starts, it is restarted and lasts until endFrame.
    //
    // sound is what the synth plays it with (see Synth::setSound()). It is set
    // when the note starts; notes already sounding keep theirs.
    void schedule(int sound, int note, int velocity, std::uint64_t startFrame, std::uint64_t endFrame);

    // Drops all pending events, including the note-offs of notes already
    // sounding, so the caller must silence the synth (Synth::allSoundOff()).
    void clear();

    // Frames rendered so far.
    std::uint64_t currentFrame() const;

    // Fills both buffers (which must be the same size) from the synth, sending
    // it each note-on and note-off when it comes due, then advances the clock.
    // Always call it with the same synth. While there is nothing to hear, it
    // fills the buffers with silence without using the synth.
    void render(Synth& synth, std::span<float> left, std::span<float> right);

private:
    struct NoteEvent {
        std::uint64_t frame;
        int sound;
        int note;
        int velocity; // 0 = note off
        std::uint64_t id; // the same for a note's on and off events

        // Later events are "greater". At the same frame, note-offs (velocity 0)
        // come first, so a repeated note stops before it starts again.
        bool operator>(const NoteEvent& other) const {
            if (frame != other.frame)
                return frame > other.frame;
            return velocity > other.velocity;
        }
    };

    void send(Synth& synth, const NoteEvent& event);

    // Whether any note is on, or will be.
    bool hasNotes() const;

    std::uint64_t m_frame = 0;
    bool m_idle = true; // no notes, and the last ones have faded out
    std::uint64_t m_nextId = 1;

    // For each MIDI note, the id of the event that started it; 0 if it's off.
    // Lets a replayed note ignore the note-off of the one it replaced.
    std::array<std::uint64_t, 128> m_sounding{};

    // std::greater puts the earliest event at top().
    std::priority_queue<NoteEvent, std::vector<NoteEvent>, std::greater<NoteEvent>> m_events;
};
