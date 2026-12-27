#pragma once

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <miniz.h>

// Extracts a .zip file.
//
// Goes through a std::ifstream, not miniz's own file functions, because those
// can't open every path on Windows (they take a char* name).
class ZipReader {
public:
	// Throws std::runtime_error if path can't be opened or isn't a zip file.
	explicit ZipReader(const std::filesystem::path& path);
	~ZipReader();

	// miniz holds a pointer to this object.
	ZipReader(const ZipReader&) = delete;
	ZipReader& operator=(const ZipReader&) = delete;

	// Extracts everything into the folder destination, which must exist. If the
	// whole zip is inside one top-level folder, as in most downloads, that
	// folder is left out and its contents go directly into destination.
	//
	// Throws std::exception on failure, including if any entry would end up
	// outside destination (that is checked before anything is written). Files
	// already extracted are left behind.
	void extractAll(const std::filesystem::path& destination);

private:
	struct Entry {
		mz_uint index;
		std::filesystem::path path; // relative to the folder being extracted to
		bool is_directory;
	};

	// Everything to extract, with safe paths. Throws if any path isn't.
	std::vector<Entry> listEntries();

	// Entries are numbered from 0 to count() - 1.
	mz_uint count();
	bool isDirectory(mz_uint index);

	// The entry's name as stored in the zip, e.g. "Samples/A4.flac". Not
	// checked: a malicious zip can contain names like "../../file".
	std::string name(mz_uint index);

	// Writes the entry's contents to the file destination, whose folder must
	// exist. Throws std::runtime_error on failure.
	void extract(mz_uint index, const std::filesystem::path& destination);

	std::string error();

	// Callbacks for miniz.
	static std::size_t read(void* opaque, mz_uint64 offset, void* buffer, std::size_t size);
	static std::size_t write(void* opaque, mz_uint64 offset, const void* buffer, std::size_t size);

	std::ifstream m_file;
	mz_zip_archive m_zip{};
};
