#include "AudioManager.h"

#include <iostream>

AudioManager::AudioManager()
{
    settings = new_fluid_settings();
    synth = new_fluid_synth(settings);

    if (fluid_synth_sfload(synth, "soundfonts/GeneralUser.sf2", 1) == FLUID_FAILED)
        std::cerr << "Failed to load SoundFont\n";

    //Acoustic Grand Piano
    fluid_synth_program_change(synth, 0, 0);

    driver = new_fluid_audio_driver(settings, synth);
    if (!driver)
        std::cerr << "Failed to initialize audio driver\n";

    seq = new_fluid_sequencer2(0);
    synthDest = fluid_sequencer_register_fluidsynth(seq, synth);
}

AudioManager::~AudioManager()
{
    delete_fluid_sequencer(seq);
    delete_fluid_audio_driver(driver);
    delete_fluid_synth(synth);
    delete_fluid_settings(settings);
}

void AudioManager::playNote(int note, unsigned int durationMs, int velocity)
{
    fluid_event_t* ev = new_fluid_event();
    fluid_event_set_source(ev, -1);
    fluid_event_set_dest(ev, synthDest);
    fluid_event_note(ev, 0, note, velocity, durationMs); 
    fluid_sequencer_send_now(seq, ev);
    delete_fluid_event(ev); 
}

void AudioManager::playMajorChord(int note) {
    playNote(note);
    playNote(note + 4);
    playNote(note + 7);
}
