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

    this->m_interval_game = new IntervalGameManager(m_audio_manager);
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

    this->m_interval_game->onUpdate();


}

void App::onShutdown() {

}