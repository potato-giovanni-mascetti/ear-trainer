#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "audio/SoundFileManager.h"

#include "audio/AudioManager.h"
#include "ResultsStore.h"
#include "SettingsStore.h"
#if EARTRAINER_DEV_TOOLS
#include "DatabaseViewer.h"
#endif
#include "games/IntervalGame.h"
#include "games/NoteGame.h"
#include "games/ChordGame.h"

#include "Paths.h"


class App {

public:

	App() {
		
		m_sound_file_manager.SetDir(Paths::dataDir() / "sounds");
	}

	void onStartup(const std::filesystem::path& asset_dir);
	void onUpdate();
	void onShutdown();


private:
	bool m_open_bad_audio_modal = false;
	bool is_open = true;


	std::unique_ptr<AudioManager> m_audio_manager;
	
	SoundFileManager m_sound_file_manager;
	

	

	// Saved game history. Empty if the database couldn't be opened: the games
	// still work, they just don't save. Declared before m_main_window_manager
	// so the games (which point at it) are destroyed first.
	std::optional<ResultsStore> m_results;

	ResultsStore* results() { return m_results ? &*m_results : nullptr; }

	// settings.json in Paths::settingsDir(). Declared before
	// m_main_window_manager for the same reason as m_results.
	SettingsStore m_settings;

	void applySavedSettings();

	MainWindowManager m_main_window_manager;

#if EARTRAINER_DEV_TOOLS
	std::unique_ptr<DatabaseViewerWindow> m_db_viewer;
	bool m_show_db_viewer = false;
#endif


	bool m_display_audio = false;

	void displayMenuBar();

	void openResultsStore();

	void displayDeleteDataModal();
	bool m_open_delete_data_modal = false;
	int m_delete_data_count = 0;
	std::string m_delete_data_error;

};