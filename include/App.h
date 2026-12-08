#pragma once

#include <filesystem>

#include "AudioManager.h"
#include "IntervalGameManager.h"

class App {

public:

	// asset_dir: folder holding the runtime assets (soundfonts/ etc.).
	void onStartup(const std::filesystem::path& asset_dir);
	void onUpdate();
	void onShutdown();


private:
	bool m_open_bad_audio_modal = false;
	bool is_open = true;
	AudioManager* m_audio_manager;
	IntervalGameManager* m_interval_game;
	
};