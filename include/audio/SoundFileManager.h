#pragma once

#include <filesystem>
#include <string>
#include <vector>

struct SoundFile {
	std::filesystem::path path;
	std::string name;
};




class SoundFileManager {
public:

	SoundFileManager(const std::filesystem::path& dir) : m_dir(dir) {}

	SoundFileManager() {

	}

	void SetDir(const std::filesystem::path& dir) {
		m_dir = dir;
	}

	// Extracts a .zip file into a new folder called name (UTF-8) in the sounds
	// folder. If everything in the zip is inside one folder, that folder's
	// contents are extracted without it. Then adds an EARTRAINER file saying
	// which .sf2 or .sfz file in it to load, unless the zip has one already.
	//
	// Blocks until done. Throws std::exception if name isn't a valid folder
	// name or is already used, or the zip can't be extracted or has no .sf2 or
	// .sfz file; nothing is left behind then.
	void Import(const std::filesystem::path& zip_path, const std::string& name);

	void Delete(const std::string& name);

	const std::vector<SoundFile> GetSavedSounds() const;
	


private:

	std::filesystem::path m_dir;

	// A file in each sound's folder containing the path of the .sf2 or .sfz
	// file to load, relative to that folder: UTF-8, with '/' separators.
	const std::string SOUND_FILE_TYPE_FILE_NAME = "EARTRAINER";

	const std::string SF2_FILE_ID = "sf2";
	const std::string SFZ_FILE_ID = "sfz";
	

};