#pragma once

#include <fluidsynth.h>


class AudioManager {
public:
    AudioManager();
    ~AudioManager();

    // Owns raw FluidSynth handles: copying would delete them twice.
    AudioManager(const AudioManager&) = delete;
    AudioManager& operator=(const AudioManager&) = delete;

    // Play a MIDI note (60 = middle C) for durationMs milliseconds.
    void playNote(int note = 60, unsigned int durationMs = 1000, int velocity = 100);

    void playMajorChord(int note);

private:
    fluid_settings_t*     settings  = nullptr;
    fluid_synth_t*        synth     = nullptr;
    fluid_audio_driver_t* driver    = nullptr;
    fluid_sequencer_t*    seq       = nullptr;
    fluid_seq_id_t        synthDest = -1;
};
