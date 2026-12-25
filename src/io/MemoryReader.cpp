#include "MemoryReader.hpp"

#include <algorithm>
#include <cstring>

MemoryReader::MemoryReader(const char *filename, const void *data, size_t size)
    : DataReader(filename),
      data(static_cast<const unsigned char *>(data)),
      size(size),
      position(0)
{
}

size_t MemoryReader::get_size() const {
    return size;
}

void MemoryReader::reset() const {
    position = 0;
}

void MemoryReader::set(size_t pos) const {
    position = std::min(pos, size);
}

size_t MemoryReader::read(void *into, size_t requested_size) const {
    const size_t available = size - position;
    const size_t read_size = std::min(requested_size, available);
    if (read_size != 0) {
        std::memcpy(into, data + position, read_size);
        position += read_size;
    }
    return read_size;
}
