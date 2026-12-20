#pragma once

#include "EarTrainerWindow.h"
#include "AudioManager.h"
#include "SettingsStore.h"


class SoundManagerScreen : public EarTrainerWindow {

    AudioManager* m_audio_manager;
    SettingsStore* m_settings;

    int m_selected_idx = 0;

public:

    SoundManagerScreen(AudioManager* audio_manager, SettingsStore* settings)
        : m_audio_manager(audio_manager), m_settings(settings),
          m_selected_idx(audio_manager->getCurrentSoundIndex()) {}

    void onWindowUpdate() override;


};