#include "settings/AudioSettings.h"
#include "AudioManager.h"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h> 

#include <vector>



void SoundManagerScreen::onWindowUpdate() {

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);


    ImGui::Begin("Audio", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);

    ImGui::Text("Current Sound: %s", this->m_audio_manager->getSounds()[this->m_audio_manager->getCurrentSoundIndex()].name.c_str());

    std::vector<Sound>& sounds = this->m_audio_manager->getSounds();

    static int selected_idx = 0; 
    ImGui::Text("All Sounds");
    if (ImGui::BeginListBox("Sounds", ImVec2(-FLT_MIN, 5 * ImGui::GetTextLineHeightWithSpacing()))) {
        for (int n = 0; n < sounds.size(); n++) {
            const bool is_selected = (selected_idx == n);


            if (ImGui::Selectable(sounds[n].name.c_str(), is_selected)) {
                selected_idx = n; 
            }

         
            if (is_selected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndListBox();
    }
    ImGui::Text("Selected: %s", sounds[selected_idx].name.c_str());

    ImGui::SameLine();

    if (ImGui::ArrowButton("##up", ImGuiDir_Up)) {
        if (selected_idx > 0)
            selected_idx--;
    }

    ImGui::SameLine(); 

   
    if (ImGui::ArrowButton("##down", ImGuiDir_Down)) {    
        if (selected_idx + 1 < this->m_audio_manager->getSounds().size())
            selected_idx++;
    }

    if (ImGui::Button("Test")) {
        this->m_audio_manager->testSound(selected_idx);
    }

    if (ImGui::Button("Set Instrument")) {
        this->m_audio_manager->setSound(selected_idx);
    }

    ImGui::End();
}