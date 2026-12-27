#include "audio/AudioManager.h"

#include "miniaudio.h"

#include <algorithm>
#include <cassert>
#include <cctype>
#include <iostream>
#include <string>
#include <vector>

#include <spdlog/spdlog.h>


#include <stdexcept>


#include "audio/Sf2Synth.h"
#include "audio/SfzSynth.h"
#include "Paths.h"

#include "audio/EmbeddedSoundFont.h"


void AudioManager::LoadSavedSounds() {
	std::vector<SoundFile> vec = this->m_sound_file_manager.GetSavedSounds();
	for (auto sound : vec) {
		try {
			LoadInstrumentsFromFile(sound.path);
		}
		catch (const std::exception& e) {
			// Skip it: one bad sound shouldn't stop the app from starting.
			spdlog::error("could not load sound {}: {}", sound.name, e.what());
		}
	}

#if EARTRAINER_EMBED_SOUNDFONT
	spdlog::info("Loading embedded soundfont");
	LoadInstrumentsFromMemory(std::as_bytes(getEmbeddedSoundFont()));
#endif

}

void AudioManager::ImportSound(const std::filesystem::path& zip_path, const std::string& name) {
	
	m_sound_file_manager.Import(zip_path, name);
}


AudioManager::AudioManager() {

	this->m_sound_file_manager.SetDir(Paths::dataDir() / "sounds");

	ma_device_config config = ma_device_config_init(ma_device_type_playback);

	
	config.playback.format = ma_format_f32; 
	config.playback.channels = 2;             
	config.sampleRate = m_config.sampleRate; 

	
	config.dataCallback = AudioManager::dataCallback;
	config.pUserData = this;

	
	if (ma_device_init(NULL, &config, &m_device) != MA_SUCCESS) {
		throw std::runtime_error("Could not open an audio device");
	}
	if (ma_device_start(&m_device) != MA_SUCCESS) {
		ma_device_uninit(&m_device);
		throw std::runtime_error("Could not start the audio device");
	}
}

AudioManager::~AudioManager() {
	// Stops the audio thread before the synths it uses are destroyed.
	ma_device_uninit(&m_device);
}

#if EARTRAINER_EMBED_SOUNDFONT
//TODO: assumes that its a .sf2 data for now.
void AudioManager::LoadInstrumentsFromMemory(const std::span<const std::byte> data) {

	const std::string source = "EMBEDDED";

	std::unique_ptr<Synth> synth = std::make_unique<Sf2Synth>(data, m_config);

	addSource(source, std::move(synth));
}
#endif


void AudioManager::LoadInstrumentsFromFile(const std::filesystem::path& path) {

	const std::string source = Paths::toUtf8(path);
	if (this->m_map.contains(source))
		return; // already loaded

	std::string file_extension = Paths::toUtf8(path.extension());
	std::transform(file_extension.begin(), file_extension.end(), file_extension.begin(),
		[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	std::unique_ptr<Synth> synth;

	if (file_extension == ".sf2") {
		synth = std::make_unique<Sf2Synth>(path, m_config);
	}
#if EARTRAINER_HAVE_SFIZZ
	else if (file_extension == ".sfz") {
		synth = std::make_unique<SfzSynth>(path, m_config);
	}
#endif
	else {
		throw std::invalid_argument("Unsupported sound file type: \"" + file_extension + "\"");
	}

	addSource(source, std::move(synth));
}


// Adds a loaded synth and lists its sounds as instruments.
void AudioManager::addSource(const std::string& source, std::unique_ptr<Synth> synth) {
	for (const SynthInstrument& sound : synth->getSounds()) {
		Instrument instrument;
		instrument.name = sound.sound_name;
		instrument.source = source;
		instrument.index = sound.synth_index;
		this->m_instruments.push_back(instrument);
	}

	std::lock_guard lock(m_mutex);
	this->m_map[source].synth = std::move(synth);
}


void AudioManager::setInstrument(int index) {

	assert(index >= 0 && index < this->m_instruments.size());

	this->m_current_index = index;
}


void AudioManager::playNote(int note_midi_val, unsigned duration_ms, int velocity) {
	playNotes(std::span<const int>(&note_midi_val, 1), duration_ms, velocity);
}

void AudioManager::playNotes(std::span<const int> notes, unsigned duration_ms, int velocity) {
	if (m_instruments.empty())
		return; 
	playNotesWith(m_current_index, notes, duration_ms, velocity);
}

void AudioManager::playNotesWith(int instrument_index, std::span<const int> notes, unsigned duration_ms, int velocity) {
	const Instrument& instrument = this->m_instruments.at(instrument_index);
	const std::uint64_t length = std::uint64_t{ duration_ms } * m_config.sampleRate / 1000;

	std::lock_guard lock(m_mutex);
	NoteScheduler& scheduler = this->m_map.at(instrument.source).scheduler;
	const std::uint64_t start = scheduler.currentFrame();
	for (int note : notes)
		scheduler.schedule(instrument.index, note, velocity, start, start + length);
}

// Runs on the audio thread: no file access, logging or allocation here.
void AudioManager::renderAudio(float* output, ma_uint32 frames) {
	std::lock_guard lock(m_mutex);

	while (frames > 0) {
		const std::size_t count = std::min<std::size_t>(frames, MAX_BLOCK_FRAMES);

		// Mix all the synths. miniaudio has already filled the output with
		// silence, and it limits the result to the valid range.
		for (auto& [name, source] : m_map) {
			source.scheduler.render(*source.synth, std::span(m_left).first(count), std::span(m_right).first(count));
			for (std::size_t i = 0; i < count; i++) {
				output[2 * i] += m_left[i];
				output[2 * i + 1] += m_right[i];
			}
		}

		output += 2 * count;
		frames -= static_cast<ma_uint32>(count);
	}
}

void AudioManager::dataCallback(ma_device* device, void* output, const void*, ma_uint32 frames)
{
	auto* self = static_cast<AudioManager*>(device->pUserData);
	self->renderAudio(static_cast<float*>(output), frames);
	
}

