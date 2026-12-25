#include "App.h"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h> 


#include "audio/EmbeddedSoundFont.h"

#include "settings/AudioSettings.h"
#include "Paths.h"
#include "stats/StatsScreen.h"
#if EARTRAINER_DEV_TOOLS
#include "DatabaseViewer.h"
#endif

#include <spdlog/spdlog.h>

void App::onStartup(const std::filesystem::path& asset_dir) {


    try {
        this->m_audio_manager = std::make_unique<AudioManager>();
    }
    catch (const std::exception& e) {
        spdlog::error("no audio: {}", e.what());
        m_open_bad_audio_modal = true;
    }

    if (this->m_audio_manager) {

#if EARTRAINER_EMBED_SOUNDFONT
        spdlog::info("Loading embedded soundfont");
        this->m_audio_manager->LoadInstrumentsFromMemory(std::as_bytes(getEmbeddedSoundFont()));
#endif

        std::vector<SoundFile> vec = this->m_sound_file_manager.GetSavedSounds();
        for (auto sound : vec) {
            try {
                this->m_audio_manager->LoadInstrumentsFromFile(sound.path);
            }
            catch (const std::exception& e) {
                // Skip it: one bad sound shouldn't stop the app from starting.
                spdlog::error("could not load sound {}: {}", sound.name, e.what());
            }
        }

        size_t s = this->m_audio_manager->getInstruments().size();
        spdlog::info("Loaded a total of {} insruments", s);
    }
	
	

    m_settings.load(Paths::settingsDir() / "settings.json");
    applySavedSettings();

    openResultsStore();
}

void App::applySavedSettings() {
    const UserSettings::Audio& audio = m_settings.get().audio;

    //if (m_audio_manager && !audio.instrument_name.empty()) {
    //    const int idx = m_audio_manager->findSoundIndex(audio.instrument_name, audio.instrument_program);
    //    if (idx >= 0) {
    //        m_audio_manager->setSound(idx);
    //        spdlog::info("restored instrument \"{}\"", m_audio_manager->getSounds()[idx].name);
    //    }
    //    else {
    //        // E.g. a different SoundFont. Keep the saved choice in the file
    //        // in case that SoundFont comes back; just use the default now.
    //        spdlog::warn("saved instrument \"{}\" (program {}) not found, using the default",
    //                     audio.instrument_name, audio.instrument_program);
    //    }
    //}
}

void App::openResultsStore() {
    const std::filesystem::path dir = Paths::dataDir();
    if (!Paths::ensureDirExists(dir)) {
        spdlog::error("could not create {}: game results won't be saved", Paths::toUtf8(dir));
        return;
    }

    const std::filesystem::path file = dir / "history.db";
    try {
        m_results.emplace(file);
        spdlog::info("saving game results to {}", Paths::toUtf8(file));
    }
    catch (const SQLite::Exception& e) {
        spdlog::error("could not open {}: {}. Game results won't be saved", Paths::toUtf8(file), e.what());
    }
}

void App::displayMenuBar() {
    
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("Game")) {
            if (ImGui::MenuItem("Interval Game", nullptr))
                this->m_main_window_manager.switchTo<IntervalGame>(this->m_audio_manager.get(), results());
            if (ImGui::MenuItem("Note Game", nullptr))
                this->m_main_window_manager.switchTo<NoteGame>(this->m_audio_manager.get(), results());
            if (ImGui::MenuItem("Chord Game", nullptr))
                this->m_main_window_manager.switchTo<ChordGame>(this->m_audio_manager.get(), results());
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Options")) {
            if (ImGui::MenuItem("Sound", nullptr, m_display_audio)) {
                this->m_main_window_manager.switchTo<SoundManagerScreen>(this->m_audio_manager.get(), &m_settings, &m_sound_file_manager);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Delete All Saved Data...", nullptr, false, results() != nullptr)) {
                m_open_delete_data_modal = true;
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Stats")) {
            if (ImGui::MenuItem("Intervals", nullptr))
                this->m_main_window_manager.switchTo<IntervalStatsScreen>(results());
            if (ImGui::MenuItem("Notes", nullptr))
                this->m_main_window_manager.switchTo<NoteStatsScreen>(results());
            if (ImGui::MenuItem("Chords", nullptr))
                this->m_main_window_manager.switchTo<ChordStatsScreen>(results());
            ImGui::EndMenu();
        }
#if EARTRAINER_DEV_TOOLS
        if (ImGui::BeginMenu("Tools")) {
            if (ImGui::MenuItem("Database Viewer", nullptr, &m_show_db_viewer)
                && m_show_db_viewer && !m_db_viewer)
                m_db_viewer = std::make_unique<DatabaseViewerWindow>(results());
            ImGui::EndMenu();
        }
#endif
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
    displayDeleteDataModal();

    this->m_main_window_manager.render();

#if EARTRAINER_DEV_TOOLS
    if (m_show_db_viewer && m_db_viewer)
        m_db_viewer->draw(&m_show_db_viewer);
#endif


}

void App::displayDeleteDataModal() {

    constexpr const char* POPUP_ID = "Delete All Saved Data?";

    // Opened here, not inside the menu: a popup is found by the ID stack it
    // was opened from, and BeginPopupModal below runs outside the menu.
    if (m_open_delete_data_modal) {
        m_open_delete_data_modal = false;
        m_delete_data_count = results() ? results()->sessionCount() : -1;
        m_delete_data_error.clear();
        ImGui::OpenPopup(POPUP_ID);
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if (!ImGui::BeginPopupModal(POPUP_ID, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        return;

    if (m_delete_data_count >= 0)
        ImGui::Text("This permanently deletes all saved data (%d saved game%s).",
                    m_delete_data_count, m_delete_data_count == 1 ? "" : "s");
    else
        ImGui::TextUnformatted("This permanently deletes all saved data.");
    ImGui::TextUnformatted("This can't be undone.");

    if (!m_delete_data_error.empty()) {
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "%s", m_delete_data_error.c_str());
    }

    ImGui::Spacing();
    ImGui::Separator();

    const ImVec2 button_size(ImGui::GetFontSize() * 8.0f, 0.0f);

    ImGui::PushStyleColor(ImGuiCol_Button,        ImVec4(0.65f, 0.15f, 0.15f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 0.20f, 0.20f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,  ImVec4(0.90f, 0.25f, 0.25f, 1.0f));
    const bool confirmed = ImGui::Button("Delete", button_size);
    ImGui::PopStyleColor(3);

    ImGui::SameLine();
    // Keyboard focus starts on Cancel, so pressing Enter can't delete by accident.
    if (ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();
    const bool cancelled = ImGui::Button("Cancel", button_size)
                        || ImGui::IsKeyPressed(ImGuiKey_Escape);

    if (confirmed) {
        if (results() && results()->deleteAllSavedData())
            ImGui::CloseCurrentPopup();
        else
            m_delete_data_error = "Couldn't delete the saved data (see the log). Nothing was deleted.";
    }
    else if (cancelled) {
        ImGui::CloseCurrentPopup();
    }

    ImGui::EndPopup();
}

void App::onShutdown() {

}