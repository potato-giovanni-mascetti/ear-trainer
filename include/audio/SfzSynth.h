#pragma once

// sfizz isn't in every build (e.g. not the web one); see CMakeLists.txt.
#if EARTRAINER_HAVE_SFIZZ

#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>

#include <sfizz.hpp>

#include "audio/SynthConfig.h"
#include "audio/synth.h"

// Plays SFZ (.sfz) instruments with sfizz.
class SfzSynth final : public Synth {
public:
    // Takes a path, not a SoundSource: an .sfz is a text file that refers to
    // separate sample files, so it can't generally be loaded from one block
    // of memory. Throws std::runtime_error if it can't be loaded.
    SfzSynth(const std::filesystem::path& path, const SynthConfig& config);

    void noteOn(int note, int velocity) override;
    void noteOff(int note) override;
    void allSoundOff() override;

    void render(std::span<float> left, std::span<float> right) override;

    // Does nothing: an .sfz file is a single sound.
    void setSound(int index) override;

private:
    // The most frames sfizz is asked for at once; render() splits longer blocks.
    static constexpr std::size_t MAX_BLOCK_FRAMES = 1024;

    std::unique_ptr<sfz::Sfizz> m_synth;
};

#endif // EARTRAINER_HAVE_SFIZZ
