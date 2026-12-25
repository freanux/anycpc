#ifndef _MEMORYREADER_HPP_
#define _MEMORYREADER_HPP_

#include "DataReader.hpp"

#include <cstddef>

class MemoryReader : public DataReader {
public:
    MemoryReader(const char *filename, const void *data, size_t size);

    size_t get_size() const override;
    void reset() const override;
    void set(size_t pos) const override;
    size_t read(void *into, size_t size) const override;

private:
    const unsigned char *data;
    size_t size;
    mutable size_t position;
};

#endif
