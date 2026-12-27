#pragma once

#include <array>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>
#include <map>
#include <mutex>


#include "miniaudio.h"

#include "audio/NoteScheduler.h"
#include "audio/SynthConfig.h"
#include "audio/synth.h"
#include "audio/SoundFileManager.h"


    
    
struct Instrument {
    std::string name;
    std::string source;
    int index;
};





class AudioManager {


public:

    // Starts audio output. Throws std::runtime_error if that fails.
    AudioManager();
    ~AudioManager();

    // The audio device holds a pointer to this object.
    AudioManager(const AudioManager&) = delete;
    AudioManager& operator=(const AudioManager&) = delete;


    void LoadSavedSounds();
    void ImportSound(const std::filesystem::path& zip_path, const std::string& name);
   
    

    // These return immediately; the notes play in the background, with the
    // current instrument.
    void playNote(int note_midi_val, unsigned duration_ms, int velocity);
    // Starts all the notes at exactly the same time.
    void playNotes(std::span<const int> notes, unsigned duration_ms, int velocity);
    // The same with any instrument, without changing the current one.
    void playNotesWith(int instrument_index, std::span<const int> notes, unsigned duration_ms, int velocity);

    const std::vector<Instrument>& getInstruments() const { return m_instruments; }

    // Used by notes played from now on. Notes already playing aren't affected.
    void setInstrument(int index);
    int getCurrentInstrument() { return m_current_index; }
    

private:

    void LoadInstrumentsFromFile(const std::filesystem::path& path);
#if EARTRAINER_EMBED_SOUNDFONT
    void LoadInstrumentsFromMemory(const std::span<const std::byte> data);
#endif

    std::vector<Instrument> m_instruments;
    int m_current_index = 0;
   
    // One loaded sound file. Each has its own scheduler, so several can play at
    // once, e.g. when testing instruments one after another.
    struct Source {
        std::unique_ptr<Synth> synth;
        NoteScheduler scheduler;
    };

    // Guards m_map, which the UI and audio threads both use.
    std::mutex m_mutex;
    std::map<std::string, Source> m_map;

    void addSource(const std::string& source, std::unique_ptr<Synth> synth);

    SynthConfig m_config;

    // Used only by renderAudio(), which renders at most this many frames at once.
    static constexpr std::size_t MAX_BLOCK_FRAMES = 1024;
    std::array<float, MAX_BLOCK_FRAMES> m_left{};
    std::array<float, MAX_BLOCK_FRAMES> m_right{};

    ma_device m_device{};

    static void dataCallback(ma_device* device, void* output, const void*, ma_uint32 frames);

    void renderAudio(float* output, ma_uint32 frames);

    SoundFileManager m_sound_file_manager;


};