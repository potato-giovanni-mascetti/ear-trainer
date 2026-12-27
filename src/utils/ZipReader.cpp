#include "utils/ZipReader.h"

#include <algorithm>
#include <iterator>
#include <stdexcept>

#include "Paths.h"

namespace fs = std::filesystem;

namespace {

// Where a zip entry goes, relative to the folder being extracted to. Throws if
// that would be outside the folder (e.g. "../../file" in a malicious zip).
fs::path safeRelativePath(std::string entry_name) {
	// Some Windows programs wrongly write '\\' as the separator.
	std::replace(entry_name.begin(), entry_name.end(), '\\', '/');

	const fs::path path = Paths::fromUtf8(entry_name);
	const bool safe = !path.empty() && !path.has_root_path()
		&& entry_name.find(':') == std::string::npos // drives and alternate streams on Windows
		&& std::none_of(path.begin(), path.end(), [](const fs::path& part) { return part == ".."; });
	if (!safe)
		throw std::runtime_error("The zip file contains an unsafe path: " + entry_name);
	return path;
}

}

ZipReader::ZipReader(const std::filesystem::path& path) : m_file(path, std::ios::binary) {
	if (!m_file)
		throw std::runtime_error("Could not open " + Paths::toUtf8(path));

	m_zip.m_pRead = &ZipReader::read;
	m_zip.m_pIO_opaque = this;
	if (!mz_zip_reader_init(&m_zip, std::filesystem::file_size(path), 0))
		throw std::runtime_error(Paths::toUtf8(path) + " is not a valid zip file: " + error());
}

ZipReader::~ZipReader() {
	mz_zip_reader_end(&m_zip);
}

void ZipReader::extractAll(const fs::path& destination) {
	// Checks every path before anything is written.
	const std::vector<Entry> entries = listEntries();

	for (const Entry& entry : entries) {
		const fs::path target = destination / entry.path;
		if (entry.is_directory) {
			fs::create_directories(target);
		}
		else {
			fs::create_directories(target.parent_path()); // zips needn't list folders
			extract(entry.index, target);
		}
	}
}

std::vector<ZipReader::Entry> ZipReader::listEntries() {
	std::vector<Entry> entries;
	for (mz_uint i = 0; i < count(); i++) {
		const fs::path path = safeRelativePath(name(i)).lexically_normal();
		if (*path.begin() == "__MACOSX")
			continue; // metadata that macOS adds next to the real contents
		entries.push_back({ i, path, isDirectory(i) });
	}

	const bool one_top_folder = !entries.empty()
		&& std::all_of(entries.begin(), entries.end(), [&](const Entry& entry) {
			const bool is_top_level_file = !entry.is_directory && !entry.path.has_parent_path();
			return !is_top_level_file && *entry.path.begin() == *entries.front().path.begin();
		});
	if (one_top_folder) {
		for (Entry& entry : entries) {
			fs::path shorter;
			for (auto part = std::next(entry.path.begin()); part != entry.path.end(); ++part)
				if (!part->empty()) // a trailing '/' gives an empty last part
					shorter /= *part;
			entry.path = shorter; // empty for the top-level folder itself
		}
	}
	return entries;
}

mz_uint ZipReader::count() {
	return mz_zip_reader_get_num_files(&m_zip);
}

bool ZipReader::isDirectory(mz_uint index) {
	return mz_zip_reader_is_file_a_directory(&m_zip, index);
}

std::string ZipReader::name(mz_uint index) {
	const mz_uint size = mz_zip_reader_get_filename(&m_zip, index, nullptr, 0); // includes the '\0'
	if (size == 0)
		throw std::runtime_error("Could not read the zip file: " + error());
	std::string result(size, '\0');
	mz_zip_reader_get_filename(&m_zip, index, result.data(), size);
	result.pop_back();
	return result;
}

void ZipReader::extract(mz_uint index, const std::filesystem::path& destination) {
	std::ofstream out(destination, std::ios::binary);
	if (!out)
		throw std::runtime_error("Could not create " + Paths::toUtf8(destination));

	const bool extracted = mz_zip_reader_extract_to_callback(&m_zip, index, &ZipReader::write, &out, 0);
	out.close();
	if (!out)
		throw std::runtime_error("Could not write " + Paths::toUtf8(destination) + " (is the disk full?)");
	if (!extracted)
		throw std::runtime_error("Could not extract " + name(index) + ": " + error());
}

std::string ZipReader::error() {
	return mz_zip_get_error_string(mz_zip_get_last_error(&m_zip));
}

std::size_t ZipReader::read(void* opaque, mz_uint64 offset, void* buffer, std::size_t size) {
	std::ifstream& file = static_cast<ZipReader*>(opaque)->m_file;
	file.clear(); // a read that reached the end would make seekg() fail
	file.seekg(static_cast<std::streamoff>(offset));
	file.read(static_cast<char*>(buffer), static_cast<std::streamsize>(size));
	return static_cast<std::size_t>(file.gcount());
}

// miniz writes each file from start to end, so the offset isn't needed.
std::size_t ZipReader::write(void* opaque, mz_uint64, const void* buffer, std::size_t size) {
	std::ofstream& out = *static_cast<std::ofstream*>(opaque);
	out.write(static_cast<const char*>(buffer), static_cast<std::streamsize>(size));
	return out ? size : 0;
}
