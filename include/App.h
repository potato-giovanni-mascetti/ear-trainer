#include "AudioManager.h"
#include "IntervalGameManager.h"

class App {

public:

	void onStartup();
	void onUpdate();
	void onShutdown();


private:
	bool m_open_bad_audio_modal = false;
	bool is_open = true;
	AudioManager* m_audio_manager;
	IntervalGameManager* m_interval_game;
	
};