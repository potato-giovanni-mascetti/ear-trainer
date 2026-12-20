#pragma once

#include <filesystem>

#include "AudioManager.h"
#include "SettingsStore.h"
#include "games/IntervalGame.h"
#include "games/NoteGame.h"
#include "games/ChordGame.h"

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

	SettingsStore m_settings;
	void applySavedSettings();
	MainWindowManager m_main_window_manager;
	

	

	bool m_display_audio = false;

	void displayMenuBar();

};