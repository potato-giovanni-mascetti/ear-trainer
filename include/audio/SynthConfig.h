#pragma once

#include <cstddef>
#include <filesystem>
#include <span>
#include <variant>

// Where a synth's sound data comes from: a file, or bytes in memory (e.g.
// embedded in the executable). The span doesn't own its bytes; they only need
// to stay valid until the synth's constructor returns.
using SoundSource = std::variant<std::filesystem::path, std::span<const std::byte>>;

// Settings fixed for a synth's lifetime.
struct SynthConfig {
    int   sampleRate = 48000; // must match the audio device
    float gain       = 0.5f;  // linear
};
