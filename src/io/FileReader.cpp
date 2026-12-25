#include "FileReader.hpp"

#include <cstdio>

FileReader::FileReader(const char *filename) : DataReader(filename) {
    f = fopen(filename, "rb");
    if (!f) {
        throw FileReaderException("Cannot open file.");
    }

    // get filelen
    fseek(f, 0, SEEK_END);
    size = static_cast<size_t>(ftell(f));
    fseek(f, 0, SEEK_SET);
}

FileReader::~FileReader() {
    fclose(f);
}

size_t FileReader::get_size() const {
    return size;
}

void FileReader::reset() const {
    fseek(f, 0, SEEK_SET);
}

void FileReader::set(size_t pos) const {
    fseek(f, pos, SEEK_SET);
}

size_t FileReader::read(void *into, size_t sz) const {
    return static_cast<size_t>(fread(into, 1, sz, f));
}
