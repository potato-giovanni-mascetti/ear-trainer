#pragma once

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <string>

#include <miniz.h>

// Reads a .zip file. Entries are numbered from 0 to count() - 1.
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

	mz_uint count();
	bool isDirectory(mz_uint index);

	// The entry's name as stored in the zip, e.g. "Samples/A4.flac". Not
	// checked: a malicious zip can contain names like "../../file".
	std::string name(mz_uint index);

	// Writes the entry's contents to the file destination, whose folder must
	// exist. Throws std::runtime_error on failure.
	void extract(mz_uint index, const std::filesystem::path& destination);

private:
	std::string error();

	// Callbacks for miniz.
	static std::size_t read(void* opaque, mz_uint64 offset, void* buffer, std::size_t size);
	static std::size_t write(void* opaque, mz_uint64 offset, const void* buffer, std::size_t size);

	std::ifstream m_file;
	mz_zip_archive m_zip{};
};
