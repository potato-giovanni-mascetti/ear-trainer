#pragma once

#include <filesystem>
#include <string>



struct UserSettings {
    struct Audio {
        std::string instrument_name;
        int instrument_index;
        std::string source;
    } audio;
};


class SettingsStore {
public:

    SettingsStore(const std::filesystem::path& file) : m_file(file) {}
    
    void load();

   
    bool save();

    UserSettings& get()  { return m_settings; }

private:
    const std::filesystem::path m_file;
    UserSettings m_settings;
};
