#include "Paths.h"

#include <cstdlib>
#include <string>
#include <system_error>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>   // SHGetKnownFolderPath
#else
#include <pwd.h>      // getpwuid
#include <unistd.h>   // getuid
#endif

namespace fs = std::filesystem;

namespace {

fs::path currentDirOrDot()
{
	std::error_code ec;
	fs::path cwd = fs::current_path(ec);
	return ec ? fs::path(".") : cwd;
}

#if defined(_WIN32)

// A Windows "known folder" such as FOLDERID_RoamingAppData; empty on failure.
fs::path knownFolder(REFKNOWNFOLDERID id)
{
	PWSTR raw = nullptr;
	fs::path result;
	if (SUCCEEDED(SHGetKnownFolderPath(id, KF_FLAG_DEFAULT, nullptr, &raw)))
		result = raw;
	CoTaskMemFree(raw); // required even when the call fails
	return result;
}

#else

// The user's home folder: $HOME, else the password database; empty if neither.
fs::path homeDir()
{
	if (const char* home = std::getenv("HOME"); home != nullptr && home[0] != '\0')
		return home;
	if (const passwd* pw = getpwuid(getuid()); pw != nullptr && pw->pw_dir != nullptr)
		return pw->pw_dir;
	return {};
}

// An XDG base directory: the variable if set to an absolute path (the spec
// says to ignore relative ones), else fallback_in_home under the home folder.
// Empty if there is no home folder either.
fs::path xdgDir(const char* var, const char* fallback_in_home)
{
	if (const char* value = std::getenv(var); value != nullptr && value[0] != '\0') {
		fs::path p(value);
		if (p.is_absolute())
			return p;
	}
	fs::path home = homeDir();
	return home.empty() ? fs::path() : home / fallback_in_home;
}

#endif

// base/EarTrainer, or a folder next to the exe when the OS gave no base, so
// the app still has somewhere to write.
fs::path appDirIn(const fs::path& base)
{
	return base.empty() ? Paths::executableDir() / Paths::APP_DIR_NAME
	                    : base / Paths::APP_DIR_NAME;
}

}


namespace Paths {

fs::path executableDir()
{
#if defined(_WIN32)
	// MAX_PATH isn't a hard limit: grow the buffer until the path fits.
	std::wstring buf(MAX_PATH, L'\0');
	for (;;) {
		DWORD len = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
		if (len == 0)
			break;
		if (len < buf.size()) {
			buf.resize(len);
			return fs::path(buf).parent_path();
		}
		buf.resize(buf.size() * 2);
	}
#elif defined(__linux__)
	std::error_code ec;
	fs::path exe = fs::read_symlink("/proc/self/exe", ec);
	if (!ec)
		return exe.parent_path();
#endif
	return currentDirOrDot();
}

fs::path settingsDir()
{
#if defined(_WIN32)
	return appDirIn(knownFolder(FOLDERID_RoamingAppData));
#elif defined(__EMSCRIPTEN__)
	return fs::path(WEB_PERSISTENT_DIR) / APP_DIR_NAME;
#elif defined(__APPLE__)
	fs::path home = homeDir();
	return appDirIn(home.empty() ? home : home / "Library/Application Support");
#else
	return appDirIn(xdgDir("XDG_CONFIG_HOME", ".config"));
#endif
}

fs::path dataDir()
{
#if defined(_WIN32)
	return appDirIn(knownFolder(FOLDERID_LocalAppData));
#elif defined(__EMSCRIPTEN__)
	return fs::path(WEB_PERSISTENT_DIR) / APP_DIR_NAME;
#elif defined(__APPLE__)
	fs::path home = homeDir();
	return appDirIn(home.empty() ? home : home / "Library/Application Support");
#else
	return appDirIn(xdgDir("XDG_DATA_HOME", ".local/share"));
#endif
}

fs::path logDir()
{
#if defined(_WIN32)
	return appDirIn(knownFolder(FOLDERID_LocalAppData)) / "logs";
#elif defined(__EMSCRIPTEN__)
	return fs::path(WEB_PERSISTENT_DIR) / APP_DIR_NAME / "logs";
#elif defined(__APPLE__)
	fs::path home = homeDir();
	return appDirIn(home.empty() ? home : home / "Library/Logs");
#else
	return appDirIn(xdgDir("XDG_STATE_HOME", ".local/state")) / "logs";
#endif
}

bool ensureDirExists(const fs::path& dir)
{
	std::error_code ec;
	fs::create_directories(dir, ec);
	return fs::is_directory(dir, ec);
}

std::string toUtf8(const fs::path& p)
{
	// C++20: u8string() returns std::u8string; copy its bytes into a std::string.
	const auto u8 = p.u8string();
	return std::string(u8.begin(), u8.end());
}

fs::path fromUtf8(const std::string& s)
{
	return fs::path(std::u8string(s.begin(), s.end()));
}

}
