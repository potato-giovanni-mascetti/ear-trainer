#pragma once

#include <filesystem>
#include <string>

// Where EarTrainer keeps its files on each OS. Every folder below is
// app-specific (it ends in "EarTrainer") and is NOT created by these
// functions: call ensureDirExists() before writing into one.
namespace Paths {

	// Folder name used inside each OS location.
	inline constexpr const char* APP_DIR_NAME = "EarTrainer";

	// Folder containing the running executable.
	//   Windows: GetModuleFileNameW
	//   Linux:   /proc/self/exe
	// Falls back to the working directory if the OS can't tell.
	std::filesystem::path executableDir();

	// User settings (small files like settings.json).
	//   Windows: %APPDATA%\EarTrainer                (roams with the user account)
	//   Linux:   $XDG_CONFIG_HOME/EarTrainer, default ~/.config/EarTrainer
	//   macOS:   ~/Library/Application Support/EarTrainer
	std::filesystem::path settingsDir();

	// App data that isn't settings (e.g. a future quiz-history database).
	//   Windows: %LOCALAPPDATA%\EarTrainer
	//   Linux:   $XDG_DATA_HOME/EarTrainer, default ~/.local/share/EarTrainer
	//   macOS:   ~/Library/Application Support/EarTrainer
	std::filesystem::path dataDir();

	// Log files.
	//   Windows: %LOCALAPPDATA%\EarTrainer\logs
	//   Linux:   $XDG_STATE_HOME/EarTrainer/logs, default ~/.local/state/EarTrainer/logs
	//   macOS:   ~/Library/Logs/EarTrainer
	std::filesystem::path logDir();

	// Creates dir and any missing parents. Returns true if it exists afterwards.
	bool ensureDirExists(const std::filesystem::path& dir);

	// The path as UTF-8 text, for logs and messages. Unlike path::string(),
	// never throws on Windows (where that uses the ANSI code page and fails on
	// characters it can't represent, e.g. some accented user names).
	std::string toUtf8(const std::filesystem::path& p);

}
