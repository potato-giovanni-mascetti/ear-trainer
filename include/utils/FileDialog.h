#pragma once

#include <filesystem>
#include <optional>

// The operating system's own file picker. Windows only for now.
namespace FileDialog {

#if defined(_WIN32)
	inline constexpr bool SUPPORTED = true;
#else
	inline constexpr bool SUPPORTED = false;
#endif

	// Asks the user to choose a .zip file. Blocks until the dialog closes.
	// Empty if they cancel, the dialog can't be shown, or !SUPPORTED.
	//
	// owner: the window the dialog belongs to and stays in front of (an HWND
	// on Windows). May be null.
	std::optional<std::filesystem::path> openZipFile(void* owner);

}
