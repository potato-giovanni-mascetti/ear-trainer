#include "utils/ZipReader.h"

#include <stdexcept>

#include "Paths.h"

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
