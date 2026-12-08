#include "AudioManager.h"

#include <filesystem>
#include <iostream>
#include <string>


AudioManager::AudioManager(fluid_settings_t* settings, fluid_synth_t* synth, fluid_audio_driver_t* driver, fluid_sequencer_t* seq, fluid_seq_id_t dest)
{
    this->m_settings = settings;
    this->m_synth = synth;
    this->m_driver = driver;
    this->m_seq = seq;
    this->m_synthDest = dest;
}

AudioManager::~AudioManager()
{
    delete_fluid_audio_driver(this->m_driver);
    delete_fluid_sequencer(this->m_seq);
    delete_fluid_synth(this->m_synth);
    delete_fluid_settings(this->m_settings);
}

void AudioManager::playNote(int note, unsigned int durationMs, int velocity)
{
    fluid_event_t* ev = new_fluid_event();
    fluid_event_set_source(ev, -1);
    fluid_event_set_dest(ev, this->m_synthDest);
    fluid_event_note(ev, 0, note, velocity, durationMs); 
    fluid_sequencer_send_now(this->m_seq, ev);
    delete_fluid_event(ev); 
}

void AudioManager::playMajorChord(int note) {
    playNote(note);
    playNote(note + 4);
    playNote(note + 7);
}


AudioManager* AudioManager::CreateAudioManager(const std::filesystem::path& asset_dir) {



    fluid_settings_t* settings = new_fluid_settings();
    if (settings == nullptr) {
        return nullptr;
    }

    fluid_synth_t*  synth = new_fluid_synth(settings);
    if (synth == nullptr) {
        delete_fluid_settings(settings);
        return nullptr;
    }

    auto s = (asset_dir / "soundfonts" / "GeneralUser.sf2").u8string();
    auto sf_path = std::string(s.begin(), s.end());

    if (fluid_synth_sfload(synth, sf_path.c_str(), 1) == FLUID_FAILED) {
        std::cerr << "Failed to load SoundFont: " << sf_path << "\n";
        delete_fluid_synth(synth);
        delete_fluid_settings(settings);
        return nullptr;
    }
        

    //Acoustic Grand Piano
    fluid_synth_program_change(synth, 0, 0);

    fluid_audio_driver_t*  driver = new_fluid_audio_driver(settings, synth);
    if (!driver) {
        std::cerr << "Failed to initialize audio driver\n";
        delete_fluid_settings(settings);
        delete_fluid_synth(synth);
        return nullptr;
    }

    fluid_sequencer_t*  seq = new_fluid_sequencer2(0);
    fluid_seq_id_t  synthDest = fluid_sequencer_register_fluidsynth(seq, synth);

    return new AudioManager(settings, synth, driver, seq, synthDest);
}