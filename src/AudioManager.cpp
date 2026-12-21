#include "AudioManager.h"

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>



#include <chrono>
#include <iostream>
#include <thread>

// Set by CMake from the EARTRAINER_EMBED_SOUNDFONT option.
#ifndef EARTRAINER_EMBED_SOUNDFONT
#define EARTRAINER_EMBED_SOUNDFONT 0
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <pthread.h>
#include <cerrno>

// FluidSynth raises its audio-driver threads' priority with this, which
// Emscripten's C library (without thread support) doesn't have. The web build
// starts no such threads (Web Audio pulls the samples, see below), so it's
// never really called; this only satisfies the linker. Weak, so a real one
// wins if Emscripten adds it.
extern "C" __attribute__((weak)) int pthread_setschedparam(pthread_t, int, const struct sched_param*)
{
    return ENOSYS;
}
#endif

#if EARTRAINER_EMBED_SOUNDFONT
#include "EmbeddedSoundFont.h"

#include <cstdio>
#include <cstring>

namespace {

// FluidSynth loads SoundFonts through file callbacks (open/read/seek/tell/close).
// These serve the SoundFont embedded in the exe instead of a file on disk:
// opening the name below returns a cursor into the embedded bytes.
constexpr const char* EMBEDDED_SOUNDFONT_NAME = "embedded:GeneralUser.sf2";

struct MemoryFile {
    const unsigned char* data;
    fluid_long_long_t size;
    fluid_long_long_t pos;
};

void* memOpen(const char* filename)
{
    if (filename == nullptr || std::strcmp(filename, EMBEDDED_SOUNDFONT_NAME) != 0)
        return nullptr;
    std::span<const unsigned char> sf = getEmbeddedSoundFont();
    if (sf.empty())
        return nullptr;
    return new MemoryFile{ sf.data(), static_cast<fluid_long_long_t>(sf.size()), 0 };
}

int memRead(void* buf, fluid_long_long_t count, void* handle)
{
    auto* f = static_cast<MemoryFile*>(handle);
    if (count < 0 || count > f->size - f->pos)
        return FLUID_FAILED;
    std::memcpy(buf, f->data + f->pos, static_cast<size_t>(count));
    f->pos += count;
    return FLUID_OK;
}

int memSeek(void* handle, fluid_long_long_t offset, int origin)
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

fluid_long_long_t memTell(void* handle)
{
    return static_cast<MemoryFile*>(handle)->pos;
}

int memClose(void* handle)
{
    delete static_cast<MemoryFile*>(handle);
    return FLUID_OK;
}

} 
#endif // EARTRAINER_EMBED_SOUNDFONT


#ifdef __EMSCRIPTEN__

// --- Web build: audio output through Web Audio ---
// FluidSynth has no browser audio driver, so a Web Audio node pulls samples
// from the synth instead. Its callback runs on the browser's main thread
// between frames, so it never races the UI's calls into the synth.

namespace {

// Frames per Web Audio callback (ScriptProcessorNode buffer size: ~46 ms at
// 44.1 kHz, enough to play without gaps).
constexpr int WEB_BLOCK_FRAMES = 2048;

// The synth being played; null renders silence.
fluid_synth_t* g_web_synth = nullptr;

// One block of output: left channel, then right channel.
float g_web_buffer[2 * WEB_BLOCK_FRAMES];

}

// Called from JavaScript (below) for each block: renders `frames` frames and
// returns where they are.
extern "C" EMSCRIPTEN_KEEPALIVE float* eartrainer_render_audio(int frames)
{
    if (frames > WEB_BLOCK_FRAMES)
        frames = WEB_BLOCK_FRAMES;
    float* left = g_web_buffer;
    float* right = g_web_buffer + WEB_BLOCK_FRAMES;
    if (g_web_synth != nullptr) {
        fluid_synth_write_float(g_web_synth, frames, left, 0, 1, right, 0, 1);
    }
    else {
        std::fill(left, left + frames, 0.0f);
        std::fill(right, right + frames, 0.0f);
    }
    return g_web_buffer;
}

// Creates the page's AudioContext and a node that plays what
// eartrainer_render_audio() renders. Returns the context's sample rate (the
// synth must render at it), or 0 if the browser has no Web Audio.
//
// Browsers keep audio suspended until the user interacts with the page, so
// the first click or key press resumes it.
EM_JS(int, eartrainer_open_web_audio, (int block_frames), {
    var AudioContextClass = window.AudioContext || window.webkitAudioContext;
    if (!AudioContextClass)
        return 0;
    var ctx = new AudioContextClass();
    var node = ctx.createScriptProcessor(block_frames, 0, 2);
    node.onaudioprocess = function (e) {
        var out = e.outputBuffer;
        var n = out.length;
        // Float index of the block in wasm memory. Read HEAPF32 each time:
        // it is replaced when memory grows.
        var at = _eartrainer_render_audio(n) >> 2;
        out.getChannelData(0).set(HEAPF32.subarray(at, at + n));
        out.getChannelData(1).set(HEAPF32.subarray(at + block_frames, at + block_frames + n));
    };
    node.connect(ctx.destination);
    var resume = function () {
        if (ctx.state !== 'running')
            ctx.resume();
    };
    ['pointerdown', 'keydown', 'touchend'].forEach(function (type) {
        document.addEventListener(type, resume, true);
    });
    // Kept reachable so the browser doesn't garbage-collect the node.
    Module['eartrainerAudio'] = { context: ctx, node: node };
    return ctx.sampleRate | 0;
});

#else

namespace {

// Starts audio output, trying each compiled-in FluidSynth driver until one
// works. On Linux, PulseAudio goes first: desktops (including PipeWire ones)
// and WSLg provide it, while FluidSynth's own default there, ALSA, often has
// no device (always under WSL) or is held by the sound server. Elsewhere the
// platform default goes first.
fluid_audio_driver_t* createAudioDriver(fluid_settings_t* settings, fluid_synth_t* synth)
{
    char* def = nullptr;
    fluid_settings_dupstr(settings, "audio.driver", &def);
    const std::string defaultName = def ? def : "";
    fluid_free(def);

    std::vector<std::string> available;
    fluid_settings_foreach_option(settings, "audio.driver", &available,
        [](void* data, const char*, const char* option) {
            static_cast<std::vector<std::string>*>(data)->push_back(option);
        });

    std::vector<std::string> order;
#if defined(__linux__)
    order.push_back("pulseaudio");
#endif
    order.push_back(defaultName);
    order.insert(order.end(), available.begin(), available.end());

    int defaultPeriodSize = 0;
    fluid_settings_getint_default(settings, "audio.period-size", &defaultPeriodSize);

    std::vector<std::string> tried;
    for (const std::string& name : order) {
        // Skip duplicates, drivers not built in, and "file" (writes a .wav
        // instead of playing).
        if (name.empty() || name == "file"
            || std::find(tried.begin(), tried.end(), name) != tried.end()
            || std::find(available.begin(), available.end(), name) == available.end())
            continue;
        tried.push_back(name);

        fluid_settings_setstr(settings, "audio.driver", name.c_str());
        // FluidSynth's PulseAudio driver asks the server to buffer just one
        // period, and the Linux default period is 64 frames (~1.5 ms): far too
        // little, so playback keeps running dry and sounds choppy, worst under
        // WSLg, whose audio goes over RDP. Give it ~46 ms instead. Other
        // drivers keep the default (ALSA buffers 16 periods, so a big period
        // there would add a lot of latency).
        fluid_settings_setint(settings, "audio.period-size",
                              name == "pulseaudio" ? 2048 : defaultPeriodSize);
        if (fluid_audio_driver_t* driver = new_fluid_audio_driver(settings, synth))
            return driver;
        std::cerr << "Audio driver '" << name << "' failed, trying the next one\n";
    }
    return nullptr;
}

} 

#endif // __EMSCRIPTEN__


AudioManager::AudioManager(fluid_settings_t* settings, fluid_synth_t* synth, fluid_audio_driver_t* driver, fluid_sequencer_t* seq, fluid_seq_id_t dest)
{
    this->m_settings = settings;
    this->m_synth = synth;
    this->m_driver = driver;
    this->m_seq = seq;
    this->m_synthDest = dest;
    this->m_cur_sound_index = 0;

   
    this->m_testSource = fluid_sequencer_register_client(seq, "testSound", nullptr, nullptr);
}

AudioManager::~AudioManager()
{
#ifdef __EMSCRIPTEN__
    if (g_web_synth == this->m_synth)
        g_web_synth = nullptr; // Web Audio renders silence from now on
#endif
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

#ifdef __EMSCRIPTEN__
    // The synth must render at the browser's audio rate.
    const int web_sample_rate = eartrainer_open_web_audio(WEB_BLOCK_FRAMES);
    if (web_sample_rate <= 0) {
        std::cerr << "This browser has no Web Audio\n";
        delete_fluid_settings(settings);
        return nullptr;
    }
    fluid_settings_setnum(settings, "synth.sample-rate", web_sample_rate);
#endif

    fluid_synth_t*  synth = new_fluid_synth(settings);
    if (synth == nullptr) {
        delete_fluid_settings(settings);
        return nullptr;
    }

#if EARTRAINER_EMBED_SOUNDFONT
    (void)asset_dir; // unused: the SoundFont is inside the exe

    // A SoundFont loader that reads from the embedded bytes. The synth takes
    // ownership of it, and tries it before its default (file) loader.
    fluid_sfloader_t* loader = new_fluid_defsfloader(settings);
    if (loader == nullptr) {
        delete_fluid_synth(synth);
        delete_fluid_settings(settings);
        return nullptr;
    }
    fluid_sfloader_set_callbacks(loader, memOpen, memRead, memSeek, memTell, memClose);
    fluid_synth_add_sfloader(synth, loader);

    const std::string sf_path = EMBEDDED_SOUNDFONT_NAME;
#else
    // FluidSynth expects a UTF-8 path.
    auto s = (asset_dir / "soundfonts" / "GeneralUser.sf2").u8string();
    const std::string sf_path(s.begin(), s.end());
#endif

    int sfont_id = fluid_synth_sfload(synth, sf_path.c_str(), 1);
    if (sfont_id == FLUID_FAILED) {
        std::cerr << "Failed to load SoundFont: " << sf_path << "\n";
        delete_fluid_synth(synth);
        delete_fluid_settings(settings);
        return nullptr;
    }


    fluid_sfont_t* sfont = fluid_synth_get_sfont_by_id(synth, sfont_id);

    fluid_sfont_iteration_start(sfont);

    std::vector<Sound> names;

    fluid_preset_t* preset = nullptr;
    while ((preset = fluid_sfont_iteration_next(sfont)) != nullptr) {
        
        Sound s;
        s.name = fluid_preset_get_name(preset);
        s.program_num = fluid_preset_get_num(preset);
        names.push_back(s);
    }


    //Acoustic Grand Piano
    fluid_synth_program_change(synth, 0, 0);

#ifdef __EMSCRIPTEN__
    // No FluidSynth driver: Web Audio pulls the samples (see above).
    fluid_audio_driver_t* driver = nullptr;
#else
    fluid_audio_driver_t*  driver = createAudioDriver(settings, synth);
    if (!driver) {
        std::cerr << "Failed to initialize audio driver\n";
        delete_fluid_synth(synth);
        delete_fluid_settings(settings);
        return nullptr;
    }
#endif

    fluid_sequencer_t*  seq = new_fluid_sequencer2(0);
    fluid_seq_id_t  synthDest = fluid_sequencer_register_fluidsynth(seq, synth);

    AudioManager* am = new AudioManager(settings, synth, driver, seq, synthDest);
    am->m_sounds = names;
#ifdef __EMSCRIPTEN__
    g_web_synth = synth; // start playing it
#endif
    return am;
}


int AudioManager::findSoundIndex(const std::string& name, int program_num) const {
    for (int i = 0; i < (int)m_sounds.size(); i++)
        if (m_sounds[i].name == name)
            return i;
    if (program_num >= 0)
        for (int i = 0; i < (int)m_sounds.size(); i++)
            if (m_sounds[i].program_num == program_num)
                return i;
    return -1;
}

void AudioManager::testSound(int sound_index) {
    const int scale_notes[] = { 60, 62, 64, 65, 67, 65, 64, 62, 60 };
    const float bpm = 180;
    const unsigned int beat_ms = static_cast<unsigned int>(60000.0f / bpm);
    const unsigned int gate_ms = beat_ms * 9 / 10; // Hold 90% of the beat for slight separation

    // Stop a test that is still playing, so clicking Test again restarts it.
    fluid_sequencer_remove_events(this->m_seq, this->m_testSource, -1, -1);
    fluid_synth_all_notes_off(this->m_synth, TEST_CHANNEL);

    // The test plays on its own channel, so the current instrument (channel 0)
    // never changes.
    fluid_synth_program_change(this->m_synth, TEST_CHANNEL, this->m_sounds[sound_index].program_num);

    // Schedule every note now; the sequencer plays them on time in the
    // background (its clock is in ms), so this returns immediately.
    const unsigned int start = fluid_sequencer_get_tick(this->m_seq);
    fluid_event_t* ev = new_fluid_event();
    fluid_event_set_source(ev, this->m_testSource);
    fluid_event_set_dest(ev, this->m_synthDest);
    for (int i = 0; i < std::size(scale_notes); i++) {
        fluid_event_note(ev, TEST_CHANNEL, scale_notes[i], 120, gate_ms);
        fluid_sequencer_send_at(this->m_seq, ev, start + i * beat_ms, 1);
    }
    delete_fluid_event(ev);
}

