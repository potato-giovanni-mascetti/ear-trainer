#include "SettingsStore.h"

#include "Paths.h"

#include <fstream>
#include <system_error>

#include <spdlog/spdlog.h>

#include <nlohmann/json.hpp>


template <typename T>
bool read_value(const nlohmann::json& obj, const char* key, T& out) {
    auto it = obj.find(key);
    if (it == obj.end())
        return false;

    try {
        out = it->get<T>();
        return true;
    }
    catch (const nlohmann::json::exception&) {
        spdlog::warn("settings: ignoring \"{}\" (wrong type), using the default", key);
        return false;
    }
}



const nlohmann::json& get_section(const nlohmann::json& obj, const char* key) {   
    auto it = obj.find(key);

    if (it != obj.end() && it->is_object()) {
        return *it;
    }

    // Returning nlohmann::json::object() here would hand back a reference
    // to a temporary that is already destroyed.
    static const nlohmann::json empty = nlohmann::json::object();
    return empty;
}

void fromJson(const nlohmann::json& j, UserSettings& s) {
    const nlohmann::json& audio = get_section(j, "audio");

    read_value<std::string>(audio, "instrument_name", s.audio.instrument_name);
    read_value<int>(audio, "instrument_program", s.audio.instrument_program);
}


void toJson(nlohmann::json& j, const UserSettings& s) {
    if (!j["audio"].is_object())
        j["audio"] = nlohmann::json::object();

    nlohmann::json& audio = j["audio"];
    audio["instrument_name"] = s.audio.instrument_name;
    audio["instrument_program"] = s.audio.instrument_program;
}



void SettingsStore::load(const std::filesystem::path& file) {
    m_file = file;
    m_settings = UserSettings{};
    

    std::error_code ec;
    if (!std::filesystem::exists(file, ec)) {
        spdlog::info("no settings file yet ({}), using defaults", Paths::toUtf8(file));
        return;
    }

    std::ifstream in(file, std::ios::binary);
    if (!in) {
        spdlog::warn("could not open {}, using default settings", Paths::toUtf8(file));
        return;
    }

    // allow_exceptions=false: a parse error gives a "discarded" value.
    // ignore_comments=true: hand-edited files with // comments still load.
    nlohmann::json parsed = nlohmann::json::parse(in, nullptr, false, true);
    in.close();

    if (parsed.is_discarded() || !parsed.is_object()) {
        std::filesystem::path bad = file;
        bad += ".bad";
        std::filesystem::rename(file, bad, ec);
        spdlog::warn("{} is not valid settings JSON, using defaults (kept the old file as {})",
                     Paths::toUtf8(file), ec ? "<rename failed>" : Paths::toUtf8(bad));
        return;
    }

    
    fromJson(parsed, m_settings);
    spdlog::info("loaded settings from {}", Paths::toUtf8(file));
}

bool SettingsStore::save() {
    if (m_file.empty()) {
        // load() was never called
        return false;
    }
         

    if (!Paths::ensureDirExists(m_file.parent_path())) {
        spdlog::error("could not create {}: settings not saved", Paths::toUtf8(m_file.parent_path()));
        return false;
    }

    nlohmann::json json = nlohmann::json::object();

    toJson(json, m_settings);

    std::filesystem::path tmp = m_file;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out << json.dump(4) << '\n';
        if (!out) {
            spdlog::error("could not write {}: settings not saved", Paths::toUtf8(tmp));
            return false;
        }
    }

    std::error_code ec;
    // replaces the old file
    std::filesystem::rename(tmp, m_file, ec); 
    if (ec) {
        spdlog::error("could not replace {}: {}. Settings not saved", Paths::toUtf8(m_file), ec.message());
        std::filesystem::remove(tmp, ec);
        return false;
    }
    return true;
}
