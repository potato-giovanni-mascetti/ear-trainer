#include "App.h"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h> 

void App::onStartup(const std::filesystem::path& asset_dir) {
	
	this->m_audio_manager = AudioManager::CreateAudioManager(asset_dir);
	if (this->m_audio_manager == nullptr) {
		
        m_open_bad_audio_modal = true;
	}

   
    this->m_interval_game = new IntervalGame(m_audio_manager);
    this->m_note_game = new NoteGame(m_audio_manager);
    this->m_chord_game = new ChordGame(m_audio_manager);

    this->m_current_game = this->m_interval_game;
}

void App::displayMenuBar() {

    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("Game")) {
            // Each game keeps its own state, so switching back resumes it.
            if (ImGui::MenuItem("Interval Game", nullptr, m_current_game == m_interval_game))
                m_current_game = m_interval_game;
            if (ImGui::MenuItem("Note Game", nullptr, m_current_game == m_note_game))
                m_current_game = m_note_game;
            if (ImGui::MenuItem("Chord Game", nullptr, m_current_game == m_chord_game))
                m_current_game = m_chord_game;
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
    this->m_current_game->onUpdate();


}

void App::onShutdown() {

}