#pragma once

#include <memory>
#include <span>

#include <fluidsynth.h>

#include "audio/SynthConfig.h"
#include "audio/synth.h"


// Plays SoundFont (.sf2) files with FluidSynth.
class Sf2Synth final : public Synth {
public:
    // Throws std::runtime_error if the SoundFont can't be loaded.
    Sf2Synth(const SoundSource& source, const SynthConfig& config) {

    }

#if EARTRAINER_EMBED_SOUNDFONT
    // Plays the SoundFont embedded in the executable.
    Sf2Synth(const std::span<const std::byte> data, const SynthConfig& config);
#endif

    Sf2Synth(const std::filesystem::path& path, const SynthConfig& config);

    void noteOn(int note, int velocity) override;
    void noteOff(int note) override;
    void allSoundOff() override;
    
    void render(std::span<float> left, std::span<float> right) override;
    

    void setSound(int index) override;

    

private:
    struct SettingsDeleter {
        void operator()(fluid_settings_t* s) const { delete_fluid_settings(s); }
    };
    struct SynthDeleter {
        void operator()(fluid_synth_t* s) const { delete_fluid_synth(s); }
    };

    // Order matters: the synth uses the settings, so it must be destroyed first
    // (members are destroyed in reverse order).
    std::unique_ptr<fluid_settings_t, SettingsDeleter> m_settings;
    std::unique_ptr<fluid_synth_t, SynthDeleter>       m_synth;


#if EARTRAINER_EMBED_SOUNDFONT
    struct EMBEDDED {
        static constexpr const char* EMBEDDED_SOUNDFONT_NAME = "embedded:GeneralUser.sf2";

        struct MemoryFile {
            const unsigned char* data;
            fluid_long_long_t size;
            fluid_long_long_t pos;
        };

        static void* memOpen(const char* filename);

        static int memRead(void* buf, fluid_long_long_t count, void* handle);

        static int memSeek(void* handle, fluid_long_long_t offset, int origin);

        static fluid_long_long_t memTell(void* handle);

        static int memClose(void* handle);
    };
#endif
};
