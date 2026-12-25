#pragma once

#include "EarTrainerWindow.h"
#include "audio/AudioManager.h"
#include "SettingsStore.h"
#include "audio/SoundFileManager.h"

#include <array>
#include <filesystem>
#include <string>


class SoundManagerScreen : public EarTrainerWindow {

    AudioManager* m_audio_manager;
    SettingsStore* m_settings;
    SoundFileManager* m_sound_files;

    int m_selected_idx = 0;

    // Importing: the user picks a .zip file, then names it in a modal, which
    // extracts it into the sounds folder.
    std::filesystem::path m_import_zip;
    std::array<char, 1024> m_import_name{}; // UTF-8; edited in the modal
    std::string m_import_error;   // shown in the modal. Empty if none.
    std::string m_import_message; // shown under the button afterwards. Empty if none.

    void chooseSoundToImport(void* owner_window);
    void displayImportModal();

public:

    SoundManagerScreen(AudioManager* audio_manager, SettingsStore* settings, SoundFileManager* sound_files)
        : m_audio_manager(audio_manager), m_settings(settings), m_sound_files(sound_files),
          m_selected_idx(0) {}

    //TODO: fix the 0

    void onWindowUpdate() override;


};