#include "audio/Sf2Synth.h"

#include <stdexcept>
#include <string>


#include <spdlog/spdlog.h>
#include <fluidsynth.h>

#ifdef __EMSCRIPTEN__
#include <pthread.h>
#include <cerrno>

// FluidSynth raises its audio-driver threads' priority with this, which
// Emscripten's C library (without thread support) doesn't have. The app never
// starts a FluidSynth driver (miniaudio plays the sound), so it's never really
// called; this only satisfies the linker. Weak, so a real one wins if
// Emscripten adds it.
extern "C" __attribute__((weak)) int pthread_setschedparam(pthread_t, int, const struct sched_param*)
{
    return ENOSYS;
}
#endif


#if EARTRAINER_EMBED_SOUNDFONT
#include "audio/EmbeddedSoundFont.h"

#include <cstdio>
#include <cstring>



void* Sf2Synth::EMBEDDED::memOpen(const char* filename)
{
    if (filename == nullptr || std::strcmp(filename, EMBEDDED_SOUNDFONT_NAME) != 0)
        return nullptr;
    std::span<const unsigned char> sf = getEmbeddedSoundFont();
    if (sf.empty())
        return nullptr;
    return new MemoryFile{ sf.data(), static_cast<fluid_long_long_t>(sf.size()), 0 };
}

int Sf2Synth::EMBEDDED::memRead(void* buf, fluid_long_long_t count, void* handle)
{
    auto* f = static_cast<MemoryFile*>(handle);
    if (count < 0 || count > f->size - f->pos)
        return FLUID_FAILED;
    std::memcpy(buf, f->data + f->pos, static_cast<size_t>(count));
    f->pos += count;
    return FLUID_OK;
}

int Sf2Synth::EMBEDDED::memSeek(void* handle, fluid_long_long_t offset, int origin)
{
    auto* f = static_cast<MemoryFile*>(handle);
    fluid_long_long_t base;
    switch (origin) {
    case SEEK_SET: base = 0; break;
    case SEEK_CUR: base = f->pos; break;
    case SEEK_END: base = f->size; break;
    default: return FLUID_FAILED;
    }
    fluid_long_long_t target = base + offset;
    if (target < 0 || target > f->size)
        return FLUID_FAILED;
    f->pos = target;
    return FLUID_OK;
}

fluid_long_long_t Sf2Synth::EMBEDDED::memTell(void* handle)
{
    return static_cast<MemoryFile*>(handle)->pos;
}

int Sf2Synth::EMBEDDED::memClose(void* handle)
{
    delete static_cast<MemoryFile*>(handle);
    return FLUID_OK;
}


Sf2Synth::Sf2Synth(const std::span<const std::byte> data, const SynthConfig& config) {
    this->m_settings = std::unique_ptr<fluid_settings_t, Sf2Synth::SettingsDeleter>(new_fluid_settings());

    if (!this->m_settings) {
        throw std::runtime_error("Could not create settings");
    }

    // These must be set before the synth is created.
    fluid_settings_setnum(this->m_settings.get(), "synth.sample-rate", config.sampleRate);
    fluid_settings_setnum(this->m_settings.get(), "synth.gain", config.gain);

    this->m_synth = std::unique_ptr<fluid_synth_t, Sf2Synth::SynthDeleter>(new_fluid_synth(this->m_settings.get()));


    if (this->m_synth == nullptr) {

        throw std::runtime_error("Could not create Synth");
    }

    

    // A SoundFont loader that reads from the embedded bytes. The synth takes
    // ownership of it, and tries it before its default (file) loader.
    fluid_sfloader_t* loader = new_fluid_defsfloader(this->m_settings.get());
    if (loader == nullptr) {
        throw std::runtime_error("");
    }
    
    fluid_sfloader_set_callbacks(loader, EMBEDDED::memOpen, EMBEDDED::memRead, EMBEDDED::memSeek, EMBEDDED::memTell, EMBEDDED::memClose);

    
    fluid_synth_add_sfloader(this->m_synth.get(), loader);

    const std::string sf_path = EMBEDDED::EMBEDDED_SOUNDFONT_NAME;



    int sfont_id = fluid_synth_sfload(this->m_synth.get(), sf_path.c_str(), 1);
    if (sfont_id == FLUID_FAILED) {
        throw std::runtime_error("could not create");
    }


    fluid_sfont_t* sfont = fluid_synth_get_sfont_by_id(this->m_synth.get(), sfont_id);

    fluid_sfont_iteration_start(sfont);

    

    fluid_preset_t* preset = nullptr;
    while ((preset = fluid_sfont_iteration_next(sfont)) != nullptr) {
        const char* name = fluid_preset_get_name(preset);
        spdlog::debug("Found Insrument: {}", name);

        SynthInstrument s;

        s.sound_name = name;
        s.synth_index = fluid_preset_get_num(preset);

        this->m_sounds.push_back(s);
        
    }

    fluid_synth_program_change(this->m_synth.get(), 0, 0);
}

#endif // EARTRAINER_EMBED_SOUNDFONT



Sf2Synth::Sf2Synth(const std::filesystem::path& path, const SynthConfig& config) {

   

    this->m_settings = std::unique_ptr<fluid_settings_t, Sf2Synth::SettingsDeleter>(new_fluid_settings());

    if (!this->m_settings) {
        throw std::runtime_error("Could not create settings");
    }

    // These must be set before the synth is created.
    fluid_settings_setnum(this->m_settings.get(), "synth.sample-rate", config.sampleRate);
    fluid_settings_setnum(this->m_settings.get(), "synth.gain", config.gain);

    this->m_synth = std::unique_ptr<fluid_synth_t, Sf2Synth::SynthDeleter>(new_fluid_synth(this->m_settings.get()));

    
    if (this->m_synth == nullptr) {
        
        throw std::runtime_error("Could not create Synth");
    }


    std::u8string p = path.u8string();
    std::string s(p.begin(), p.end());
    

   
    int sfont_id = fluid_synth_sfload(this->m_synth.get(), s.c_str(), 1);
    if (sfont_id == FLUID_FAILED) {
        throw std::runtime_error("could not create");
    }


    fluid_sfont_t* sfont = fluid_synth_get_sfont_by_id(this->m_synth.get(), sfont_id);

    fluid_sfont_iteration_start(sfont);

    

    fluid_preset_t* preset = nullptr;
    while ((preset = fluid_sfont_iteration_next(sfont)) != nullptr) {
        const char* name = fluid_preset_get_name(preset);
        spdlog::debug("Found Insrument: {}", name);

        SynthInstrument s;

        s.sound_name = name;
        s.synth_index = fluid_preset_get_num(preset);

        this->m_sounds.push_back(s);

      
    }


   
    fluid_synth_program_change(this->m_synth.get(), 0, 0);
}



void Sf2Synth::setSound(int index) {
    
    // Runs on the audio thread, so no logging here.
    fluid_synth_program_change(this->m_synth.get(), 0, index);
    
}


void Sf2Synth::render(std::span<float> left, std::span<float> right) {
    
    fluid_synth_write_float(
        this->m_synth.get(),
        static_cast<int>(left.size()),
        left.data(), 0, 1,
        right.data(), 0, 1
    );
}

void Sf2Synth::noteOn(int note, int velocity) {
    
    fluid_synth_noteon(this->m_synth.get(), 0, note, velocity);
}
void Sf2Synth::noteOff(int note)  {
    fluid_synth_noteoff(this->m_synth.get(), 0, note);
}

void Sf2Synth::allSoundOff() {
    fluid_synth_all_sounds_off(this->m_synth.get(), 0);
}
