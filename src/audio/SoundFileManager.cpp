#include "audio/SoundFileManager.h"

#include "Paths.h"
#include "utils/ZipReader.h"

#include <spdlog/spdlog.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <system_error>

namespace fs = std::filesystem;

namespace {

fs::path fromUtf8(const std::string& s) {
	return fs::path(std::u8string(s.begin(), s.end()));
}

// Where a zip entry goes, relative to the folder being extracted to. Throws if
// that would be outside the folder (e.g. "../../file" in a malicious zip).
fs::path safeRelativePath(std::string entry_name) {
	// Some Windows programs wrongly write '\\' as the separator.
	std::replace(entry_name.begin(), entry_name.end(), '\\', '/');

	const fs::path path = fromUtf8(entry_name);
	const bool safe = !path.empty() && !path.has_root_path()
		&& entry_name.find(':') == std::string::npos // drives and alternate streams on Windows
		&& std::none_of(path.begin(), path.end(), [](const fs::path& part) { return part == ".."; });
	if (!safe)
		throw std::runtime_error("The zip file contains an unsafe path: " + entry_name);
	return path;
}

struct ZipEntry {
	mz_uint index;
	fs::path path; // relative to the folder being extracted to
	bool is_directory;
};

// Everything to extract. If the whole zip is inside one top-level folder, as
// in most downloads, that folder is left out of the paths, so its contents go
// directly into the destination.
std::vector<ZipEntry> listEntries(ZipReader& zip) {
	std::vector<ZipEntry> entries;
	for (mz_uint i = 0; i < zip.count(); i++) {
		const fs::path path = safeRelativePath(zip.name(i)).lexically_normal();
		if (*path.begin() == "__MACOSX")
			continue; // metadata that macOS adds next to the real contents
		entries.push_back({ i, path, zip.isDirectory(i) });
	}

	const bool one_top_folder = !entries.empty()
		&& std::all_of(entries.begin(), entries.end(), [&](const ZipEntry& entry) {
			const bool is_top_level_file = !entry.is_directory && !entry.path.has_parent_path();
			return !is_top_level_file && *entry.path.begin() == *entries.front().path.begin();
		});
	if (one_top_folder) {
		for (ZipEntry& entry : entries) {
			fs::path shorter;
			for (auto part = std::next(entry.path.begin()); part != entry.path.end(); ++part)
				if (!part->empty()) // a trailing '/' gives an empty last part
					shorter /= *part;
			entry.path = shorter; // empty for the top-level folder itself
		}
	}
	return entries;
}

// Whether name can be used as the name of a folder directly in another one.
bool isValidFolderName(const std::string& name) {
	return !name.empty()
		&& name.back() != '.' && name.back() != ' ' // Windows drops these; also covers "." and ".."
		&& name.find_first_of("/\\:*?\"<>|") == std::string::npos;
}

bool isSoundFile(const fs::path& path) {
	std::string extension = Paths::toUtf8(path.extension());
	std::transform(extension.begin(), extension.end(), extension.begin(),
		[](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	const bool hidden = Paths::toUtf8(path.filename()).starts_with('.'); // e.g. macOS's "._Piano.sfz"
	return !hidden && (extension == ".sf2" || extension == ".sfz");
}

// The .sf2 or .sfz file to load from a sound's folder, relative to it. If there
// are several, takes one closest to the top (libraries often keep .sfz files
// that are only parts of the main one in subfolders), first by name. Throws if
// there are none.
fs::path findSoundFile(const fs::path& folder) {
	std::vector<fs::path> found;
	for (const auto& entry : fs::recursive_directory_iterator(folder))
		if (entry.is_regular_file() && isSoundFile(entry.path()))
			found.push_back(entry.path().lexically_relative(folder));

	if (found.empty())
		throw std::runtime_error("The zip file has no .sf2 or .sfz file");

	const fs::path best = *std::min_element(found.begin(), found.end(), [](const fs::path& a, const fs::path& b) {
		const auto depth_a = std::distance(a.begin(), a.end());
		const auto depth_b = std::distance(b.begin(), b.end());
		return depth_a != depth_b ? depth_a < depth_b : a < b;
	});
	if (found.size() > 1)
		spdlog::warn("found {} sound files, using {}", found.size(), Paths::toUtf8(best));
	return best;
}

void writeFile(const fs::path& path, const std::string& contents) {
	std::ofstream file(path, std::ios::binary);
	file << contents;
	file.close();
	if (!file)
		throw std::runtime_error("Could not write " + Paths::toUtf8(path));
}

}

std::string readFile(const std::filesystem::path& filename) {
	std::ifstream file(filename);
	if (!file.is_open()) {
		throw std::runtime_error("Could not open file: " + Paths::toUtf8(filename));
	}

	std::ostringstream buffer;
	buffer << file.rdbuf(); // Reads the entire file buffer at once
	return buffer.str();
}

const std::vector<SoundFile> SoundFileManager::GetSavedSounds()  const {
	
	std::vector<SoundFile> res;

	spdlog::info("Loading Saved Sounds from: {}", Paths::toUtf8(this->m_dir));

	if (!std::filesystem::is_directory(this->m_dir)) {
		spdlog::info("%s directory not present, creating it", this->m_dir.string().c_str());
		std::filesystem::create_directories(this->m_dir);
	}

	for (const auto& entry : std::filesystem::directory_iterator(this->m_dir)) {
		if (entry.is_directory()) {
			auto classifier_path = entry / std::filesystem::path(SOUND_FILE_TYPE_FILE_NAME);

			if (std::filesystem::is_regular_file(classifier_path)) {
				std::string contents = readFile(classifier_path);

				std::filesystem::path specified_sound_file_path(entry.path() / fromUtf8(contents));

				if (std::filesystem::is_regular_file(specified_sound_file_path)) {
					SoundFile sf;
					sf.path = specified_sound_file_path;
					sf.name = Paths::toUtf8(entry.path().filename());


					spdlog::info("Found sound with name {} and path {}", sf.name, Paths::toUtf8(sf.path));

					res.push_back(sf);
				}
				else {
					spdlog::warn("NOT FOUND: {}", Paths::toUtf8(specified_sound_file_path));
				}

				

				
			}
			else
			{
				spdlog::warn("{} file not found - skipping", Paths::toUtf8(classifier_path));
			}

			
		}
		else {
			spdlog::warn("{} is not a directory - skipping", Paths::toUtf8(entry.path()));
		}
	}

	return res;

}

//there may be multiple methods of failure
void SoundFileManager::Import(const std::filesystem::path& zip_path, const std::string& name) {
	if (!isValidFolderName(name))
		throw std::invalid_argument("\"" + name + "\" can't be used as a folder name");

	// Before creating anything, in case it isn't a usable zip.
	ZipReader zip(zip_path);
	const std::vector<ZipEntry> entries = listEntries(zip);

	const fs::path destination = m_dir / fromUtf8(name);
	fs::create_directories(m_dir);
	if (!fs::create_directory(destination))
		throw std::runtime_error("There is already a sound called \"" + name + "\"");

	try {
		for (const ZipEntry& entry : entries) {
			const fs::path target = destination / entry.path;
			if (entry.is_directory) {
				fs::create_directories(target);
			}
			else {
				fs::create_directories(target.parent_path()); // zips needn't list folders
				zip.extract(entry.index, target);
			}
		}

		const fs::path sound_file = findSoundFile(destination);
		const fs::path marker = destination / SOUND_FILE_TYPE_FILE_NAME;
		if (!fs::exists(marker)) {
			const std::u8string relative = sound_file.generic_u8string();
			writeFile(marker, std::string(relative.begin(), relative.end()));
		}
	}
	catch (...) {
		// Only the folder created above. Keep the original error if this fails.
		std::error_code ec;
		fs::remove_all(destination, ec);
		throw;
	}

	spdlog::info("extracted {} to {}", Paths::toUtf8(zip_path), Paths::toUtf8(destination));
}
