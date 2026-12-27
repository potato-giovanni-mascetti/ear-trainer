#include "audio/SfzSynth.h"

#if EARTRAINER_HAVE_SFIZZ

#include <algorithm>
#include <cassert>
#include <cmath>
#include <stdexcept>

#include "Paths.h"

SfzSynth::SfzSynth(const std::filesystem::path& path, const SynthConfig& config)
    : m_synth(std::make_unique<sfz::Sfizz>())
{
    m_synth->setSampleRate(static_cast<float>(config.sampleRate));
    m_synth->setSamplesPerBlock(static_cast<int>(MAX_BLOCK_FRAMES));
    m_synth->setVolume(20.0f * std::log10(config.gain)); // in decibels

    // sfizz expects a UTF-8 path.
    const std::string file = Paths::toUtf8(path);
    if (!m_synth->loadSfzFile(file))
        throw std::runtime_error("Could not load SFZ file: " + file);

    // sfizz leaves out the regions whose samples it can't find.
    if (m_synth->getNumRegions() == 0)
        throw std::runtime_error("None of the samples were found for SFZ file: " + file);

    // The format has no field for the instrument's name.
    m_sounds.push_back({ Paths::toUtf8(path.stem()), 0 });
}

// The 0s below are delays, in frames from the start of the next block.
// NoteScheduler already splits blocks where notes start and stop.

void SfzSynth::noteOn(int note, int velocity)
{
    m_synth->noteOn(0, note, velocity);
}

void SfzSynth::noteOff(int note)
{
    m_synth->noteOff(0, note, 0);
}

void SfzSynth::allSoundOff()
{
    m_synth->allSoundOff();
}

void SfzSynth::render(std::span<float> left, std::span<float> right)
{
    assert(left.size() == right.size());

    for (std::size_t done = 0; done < left.size();) {
        const std::size_t count = std::min(left.size() - done, MAX_BLOCK_FRAMES);
        float* channels[] = { left.data() + done, right.data() + done };
        m_synth->renderBlock(channels, count);
        done += count;
    }
}

void SfzSynth::setSound(int)
{
}

#endif // EARTRAINER_HAVE_SFIZZ
