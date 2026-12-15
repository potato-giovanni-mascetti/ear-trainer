#pragma once

#include "EarTrainerWindow.h"
#include "AudioManager.h"


class SoundManagerScreen : public EarTrainerWindow {

    AudioManager* m_audio_manager;

public:

    SoundManagerScreen(AudioManager* audio_manager) {
        this->m_audio_manager = audio_manager;
    }

    void onWindowUpdate() override;


};