#pragma once

#include <filesystem>

#include "AudioManager.h"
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
	

	IntervalGame* m_interval_game;
	NoteGame* m_note_game;
	ChordGame* m_chord_game;

	QuizGame* m_current_game = nullptr;

	void displayMenuBar();

};