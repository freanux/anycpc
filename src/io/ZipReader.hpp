#ifndef _ZIPREADER_HPP_
#define _ZIPREADER_HPP_

#include "DataReader.hpp"
#include "Exception.hpp"

#include <zlib.h>

#include <string>
#include <vector>
#include <cstdio>
#include <cstdint>

class ZipReaderException : public Exception {
public:
    ZipReaderException(const char *msg) : Exception(msg) { }
    ZipReaderException(const std::string& msg) : Exception(msg) { }
};

class ZipReader : public DataReader {
private:
    ZipReader(const ZipReader&);
    ZipReader& operator=(const ZipReader&);

public:
    struct File {
        std::string filename;
        size_t sz;
        size_t compressed_sz;
        size_t ofs;
        std::uint32_t crc;
        std::uint16_t compression_method;
        std::uint16_t flags;
    };

    typedef std::vector<File> Files;

    ZipReader(const char *filename);
    virtual ~ZipReader();

    DataReader& extract(std::string filename);
    const Files& get_files() const;

    // DataReader
    virtual size_t get_size() const;
    virtual void reset() const;
    virtual void set(size_t pos) const;
    virtual size_t read(void *into, size_t sz) const;

private:
    FILE *f;
    unsigned char *data;
    size_t datalen;
    mutable size_t current_pos;

    Files files;
    unsigned char buffer[16384];
    unsigned char outbuf[16384];

    void read_directory();
    void throw_corrupt_file(const std::string& msg);
    void throw_inflate_failed(const std::string& msg);
    const File& get_file(const std::string& filename);
    void delete_data();
};

#endif
