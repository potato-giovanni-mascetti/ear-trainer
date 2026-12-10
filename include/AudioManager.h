#pragma once

#include <filesystem>

#include <fluidsynth.h>


class AudioManager {
public:

    // asset_dir: folder holding soundfonts/ (normally the executable's folder).
    // Ignored when the SoundFont is embedded (CMake option EARTRAINER_EMBED_SOUNDFONT).
    static AudioManager* CreateAudioManager(const std::filesystem::path& asset_dir);
   
    ~AudioManager();

    // Owns raw FluidSynth handles: copying would delete them twice.
    AudioManager(const AudioManager&) = delete;
    AudioManager& operator=(const AudioManager&) = delete;

    // Play a MIDI note (60 = middle C) for durationMs milliseconds.
    void playNote(int note = 60, unsigned int durationMs = 1000, int velocity = 100);

    void playMajorChord(int note);

private:

    AudioManager(fluid_settings_t* settings, fluid_synth_t* synth, fluid_audio_driver_t* driver, fluid_sequencer_t* seq, fluid_seq_id_t dest);

    fluid_settings_t*     m_settings  = nullptr;
    fluid_synth_t*        m_synth     = nullptr;
    fluid_audio_driver_t* m_driver    = nullptr;
    fluid_sequencer_t*    m_seq       = nullptr;
    fluid_seq_id_t        m_synthDest = -1;
};
