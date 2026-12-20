#include "App.h"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h> 

#include "settings/AudioSettings.h"
#include "Paths.h"

#include <spdlog/spdlog.h>

void App::onStartup(const std::filesystem::path& asset_dir) {
	
	this->m_audio_manager = AudioManager::CreateAudioManager(asset_dir);
	if (this->m_audio_manager == nullptr) {
		
        m_open_bad_audio_modal = true;
	}

    m_settings.load(Paths::settingsDir() / "settings.json");
    applySavedSettings();
}

void App::applySavedSettings() {
    const UserSettings::Audio& audio = m_settings.get().audio;

    if (m_audio_manager && !audio.instrument_name.empty()) {
        const int idx = m_audio_manager->findSoundIndex(audio.instrument_name, audio.instrument_program);
        if (idx >= 0) {
            m_audio_manager->setSound(idx);
            spdlog::info("restored instrument \"{}\"", m_audio_manager->getSounds()[idx].name);
        }
        else {
            // E.g. a different SoundFont. Keep the saved choice in the file
            // in case that SoundFont comes back; just use the default now.
            spdlog::warn("saved instrument \"{}\" (program {}) not found, using the default",
                         audio.instrument_name, audio.instrument_program);
        }
    }
}
void App::displayMenuBar() {
    
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("Game")) {
            // Each game keeps its own state, so switching back resumes it.
            if (ImGui::MenuItem("Interval Game", nullptr))
                this->m_main_window_manager.switchTo<IntervalGame>(this->m_audio_manager);
            if (ImGui::MenuItem("Note Game", nullptr))
                this->m_main_window_manager.switchTo<NoteGame>(this->m_audio_manager);
            if (ImGui::MenuItem("Chord Game", nullptr))
                this->m_main_window_manager.switchTo<ChordGame>(this->m_audio_manager);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Options")) {
            if (ImGui::MenuItem("Sound", nullptr, m_display_audio)) {
                this->m_main_window_manager.switchTo<SoundManagerScreen>(this->m_audio_manager, &this->m_settings);
            }
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
}

void App::onUpdate() {

    if (m_open_bad_audio_modal) {
        ImGui::OpenPopup("Error Loading Audio");
        is_open = true;     
        m_open_bad_audio_modal = false;  // open once, not every frame
    }


    if (ImGui::BeginPopupModal("Error Loading Audio", &is_open, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("There was an error loading audio - you will not hear anything!");
        ImGui::Separator();

        if (ImGui::Button("Ok", ImVec2(120, 0))) {
            ImGui::CloseCurrentPopup();
        }
       
        ImGui::EndPopup();
    }

    displayMenuBar();

    // The game window fills the viewport's work area, which is the space
    // below the menu bar.
    this->m_main_window_manager.render();


}

void App::onShutdown() {

}