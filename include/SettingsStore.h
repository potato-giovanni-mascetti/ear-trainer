#pragma once

#include <filesystem>
#include <string>



struct UserSettings {
    struct Audio {
        std::string instrument_name;
        int instrument_program = -1;
    } audio;
};


class SettingsStore {
public:
    
    void load(const std::filesystem::path& file);

   
    bool save();

    UserSettings& get() { return m_settings; }
    const UserSettings& get() const { return m_settings; }

private:
    std::filesystem::path m_file;
    UserSettings m_settings;
};
