#include "audio/NoteScheduler.h"

#include <algorithm>
#include <cassert>
#include <cmath>

void NoteScheduler::schedule(int sound, int note, int velocity, std::uint64_t startFrame, std::uint64_t endFrame)
{
    assert(note >= 0 && note < static_cast<int>(m_sounding.size()));
    if (velocity <= 0 || endFrame <= startFrame)
        return;

    const std::uint64_t id = m_nextId++;
    m_events.push({ startFrame, sound, note, velocity, id });
    m_events.push({ endFrame, sound, note, 0, id });
    m_idle = false;
}

void NoteScheduler::clear()
{
    m_events = {};
    m_sounding.fill(0);
}

std::uint64_t NoteScheduler::currentFrame() const
{
    return m_frame;
}

bool NoteScheduler::hasNotes() const
{
    // A note that is on always has its note-off pending.
    return !m_events.empty();
}

void NoteScheduler::send(Synth& synth, const NoteEvent& event)
{
    std::uint64_t& sounding = m_sounding[event.note];

    if (event.velocity > 0) {
        if (sounding != 0)
            synth.noteOff(event.note);
        synth.setSound(event.sound);
        synth.noteOn(event.note, event.velocity);
        sounding = event.id;
    }
    else if (sounding == event.id) {
        synth.noteOff(event.note);
        sounding = 0;
    }
}

void NoteScheduler::render(Synth& synth, std::span<float> left, std::span<float> right)
{
    assert(left.size() == right.size());

    if (m_idle) {
        std::fill(left.begin(), left.end(), 0.0f);
        std::fill(right.begin(), right.end(), 0.0f);
        m_frame += left.size();
        return;
    }

    std::size_t done = 0;
    while (done < left.size()) {
        while (!m_events.empty() && m_events.top().frame <= m_frame) {
            const NoteEvent event = m_events.top();
            m_events.pop();
            send(synth, event);
        }

        // Render up to the next event, which is now always in the future.
        std::size_t count = left.size() - done;
        if (!m_events.empty())
            count = static_cast<std::size_t>(
                std::min<std::uint64_t>(count, m_events.top().frame - m_frame));

        synth.render(left.subspan(done, count), right.subspan(done, count));
        done += count;
        m_frame += count;
    }

    // After the last note, wait for its release and reverb to fade out.
    const auto silent = [](float sample) { return std::abs(sample) < 1e-5f; }; // -100 dB
    m_idle = !hasNotes()
        && std::all_of(left.begin(), left.end(), silent)
        && std::all_of(right.begin(), right.end(), silent);
}
