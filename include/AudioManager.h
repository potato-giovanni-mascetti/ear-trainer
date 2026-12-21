#pragma once

#include <filesystem>
#include <string>
#include <vector>
#include <fluidsynth.h>

#include "EarTrainerWindow.h"

struct Sound {
    std::string name;
    int program_num;
};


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

    

    std::vector<Sound>& getSounds() {
        return this->m_sounds;
    }

    int getCurrentSoundIndex() {
        return this->m_cur_sound_index;
    }

    // Index of the sound with this name, else (if program >= 0) the first
    // with this program number; -1 if neither is found. For restoring a
    // saved instrument (see UserSettings::Audio).
    int findSoundIndex(const std::string& name, int program) const;

    //returns index of the prev sound
    int setSound(int sound_index) {
        int old = this->m_cur_sound_index;

       
       fluid_synth_program_change(this->m_synth, 0, this->m_sounds[sound_index].program_num);

       this->m_cur_sound_index = sound_index;

        return old;
    }



    // Plays a short scale with the given sound, without changing the current
    // one. Returns immediately: the notes play in the background.
    void testSound(int sound_index);
private:

    static constexpr int TEST_CHANNEL = 1;

    AudioManager(fluid_settings_t* settings, fluid_synth_t* synth, fluid_audio_driver_t* driver, fluid_sequencer_t* seq, fluid_seq_id_t dest);

    fluid_settings_t*     m_settings  = nullptr;
    fluid_synth_t*        m_synth     = nullptr;
    fluid_audio_driver_t* m_driver    = nullptr;
    fluid_sequencer_t*    m_seq       = nullptr;
    fluid_seq_id_t        m_synthDest = -1;
    fluid_seq_id_t        m_testSource = -1;


    std::vector<Sound> m_sounds;
    int m_cur_sound_index;
};
