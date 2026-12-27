#pragma once


#include <span>
#include <string>
#include <vector>

struct SynthInstrument {
    std::string sound_name;
    int synth_index;
};

// A software instrument. The sounds are loaded by the subclass's constructor
// (which throws if that fails) and can't be changed afterwards: to use other
// sounds, create another synth (see CreateSynth.h).
class Synth {
public:
    virtual ~Synth() = default;

    // Subclasses own engine handles.
    Synth(const Synth&) = delete;
    Synth& operator=(const Synth&) = delete;

    // note: MIDI note (60 = middle C). velocity: 1-127.
    virtual void noteOn(int note, int velocity) = 0;
    virtual void noteOff(int note) = 0;

    // Silences everything at once, without the notes' natural release.
    virtual void allSoundOff() = 0;

    // Overwrites both buffers, which must be the same size, with the next
    // samples. Called from the audio callback.
    virtual void render(std::span<float> left, std::span<float> right) = 0;

    const std::vector<SynthInstrument>& getSounds() {
        return m_sounds;
    }

    virtual void setSound(int index) = 0;

protected:
    Synth() = default;

    std::vector<SynthInstrument> m_sounds;
};
