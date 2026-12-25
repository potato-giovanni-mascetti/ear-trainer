#include "settings/AudioSettings.h"
#include "audio/AudioManager.h"
#include "utils/FileDialog.h"
#include "Paths.h"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h> 

#include <spdlog/spdlog.h>

#include <exception>
#include <vector>



namespace {

constexpr const char* IMPORT_POPUP_ID = "Name Imported Sound";

// Without leading and trailing spaces.
std::string trimmed(const std::string& s) {
    const size_t first = s.find_first_not_of(' ');
    if (first == std::string::npos)
        return "";
    return s.substr(first, s.find_last_not_of(' ') - first + 1);
}

}

// Must be called from the same window as displayImportModal(), or ImGui won't
// find the popup.
void SoundManagerScreen::chooseSoundToImport(void* owner_window) {
    const auto zip = FileDialog::openZipFile(owner_window);
    if (!zip)
        return; // cancelled

    m_import_zip = *zip;
    m_import_error.clear();
    m_import_message.clear();

    // Suggest the file's name: "My Piano.zip" -> "My Piano".
    const std::string name = Paths::toUtf8(zip->stem());
    m_import_name.fill('\0');
    name.copy(m_import_name.data(), m_import_name.size() - 1);

    ImGui::OpenPopup(IMPORT_POPUP_ID);
}

void SoundManagerScreen::displayImportModal() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if (!ImGui::BeginPopupModal(IMPORT_POPUP_ID, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;

    const float width = ImGui::GetFontSize() * 20.0f;
    ImGui::PushTextWrapPos(width);
    ImGui::Text("Enter a name for %s", Paths::toUtf8(m_import_zip.filename()).c_str());
    ImGui::PopTextWrapPos();

    // Start with the suggested name selected, so typing replaces it.
    if (ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();
    ImGui::SetNextItemWidth(width);
    const bool entered = ImGui::InputText("##name", m_import_name.data(), m_import_name.size(),
        ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);

    if (!m_import_error.empty()) {
        ImGui::PushTextWrapPos(width);
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", m_import_error.c_str());
        ImGui::PopTextWrapPos();
    }

    ImGui::Spacing();
    ImGui::Separator();

    const std::string name = trimmed(m_import_name.data());
    const ImVec2 button_size(ImGui::GetFontSize() * 8.0f, 0.0f);


    ImGui::BeginDisabled(name.empty());
    const bool confirmed = ImGui::Button("Import", button_size) || (entered && !name.empty());
    ImGui::EndDisabled();

    ImGui::SameLine();
    const bool cancelled = ImGui::Button("Cancel", button_size)
                        || ImGui::IsKeyPressed(ImGuiKey_Escape);

    if (confirmed) {
        try {
            m_sound_files->Import(m_import_zip, name);
            m_import_message = "Imported \"" + name + "\"";
            ImGui::CloseCurrentPopup();
        }
        catch (const std::exception& e) {
            // Stay open, so the user can try another name.
            spdlog::error("could not import {}: {}", Paths::toUtf8(m_import_zip), e.what());
            m_import_error = e.what();
        }
    }
    else if (cancelled) {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void SoundManagerScreen::onWindowUpdate() {

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);


    ImGui::Begin("Audio", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse
        // Full-screen background: clicking it mustn't cover floating tool windows.
        | ImGuiWindowFlags_NoBringToFrontOnFocus);

    if (m_audio_manager != nullptr && m_audio_manager->getInstruments().empty()) {
        ImGui::Text("No sounds saved to disk.");
    }

    // Without any sounds there is nothing to choose from, only to import.
    if (m_audio_manager != nullptr && !m_audio_manager->getInstruments().empty()) {

    int cur_ins_index = this->m_audio_manager->getCurrentInstrument();

    const char* s  = this->m_audio_manager->getInstruments()[cur_ins_index].name.c_str();

    ImGui::Text("Current Sound: %s", s);

    auto& sounds = this->m_audio_manager->getInstruments();
        
    

    ImGui::Text("All Sounds");
    if (ImGui::BeginListBox("Sounds", ImVec2(-FLT_MIN, 5 * ImGui::GetTextLineHeightWithSpacing()))) {
        for (int n = 0; n < sounds.size(); n++) {
            const bool is_selected = (m_selected_idx == n);


            if (ImGui::Selectable(sounds[n].name.c_str(), is_selected)) {
                m_selected_idx = n; 
            }

         
            if (is_selected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndListBox();
    }
    ImGui::Text("Selected: %s", sounds[m_selected_idx].name.c_str());

    ImGui::SameLine();

    if (ImGui::ArrowButton("##up", ImGuiDir_Up)) {
        if (m_selected_idx > 0)
            m_selected_idx--;
    }

    ImGui::SameLine(); 

   
    if (ImGui::ArrowButton("##down", ImGuiDir_Down)) {    
        if (m_selected_idx + 1 < sounds.size())
            m_selected_idx++;
    }

    ImGui::SameLine();
    if (ImGui::Button("Test")) {
        const int chord[] = { 60, 64, 67 };
        this->m_audio_manager->playNotesWith(m_selected_idx, chord, 1000, 100);
    }

    if (ImGui::Button("Set Instrument")) {

        this->m_audio_manager->setInstrument(m_selected_idx);


        UserSettings::Audio& audio = this->m_settings->get().audio;
        audio.instrument_name = sounds[m_selected_idx].name;
        audio.instrument_program = m_selected_idx;
        this->m_settings->save();
    }
    }

    ImGui::BeginDisabled(!FileDialog::SUPPORTED);
    if (ImGui::Button("Import Sound")) {
        chooseSoundToImport(viewport->PlatformHandleRaw);
    }
    ImGui::EndDisabled();
    displayImportModal();

    if (!m_import_message.empty())
        ImGui::TextWrapped("%s", m_import_message.c_str());

    ImGui::End();
}