#include "ZipReader.hpp"

#include <cstring>
#include <algorithm>
#include <limits>
#include <vector>

namespace {

std::uint16_t little_endian_16(const unsigned char *data) {
    return static_cast<std::uint16_t>(data[0]) |
           static_cast<std::uint16_t>(data[1]) << 8;
}

std::uint32_t little_endian_32(const unsigned char *data) {
    return static_cast<std::uint32_t>(data[0]) |
           static_cast<std::uint32_t>(data[1]) << 8 |
           static_cast<std::uint32_t>(data[2]) << 16 |
           static_cast<std::uint32_t>(data[3]) << 24;
}

}

class ZStream : public z_stream {
public:
    ZStream() {
        z_stream *base = this;
        memset(base, 0, sizeof *base);
        int status = inflateInit2(this, -MAX_WBITS);
        if (status != Z_OK) {
            throw ZipReaderException("inflateInit2() failed.");
        }
    }

    ~ZStream() {
        inflateEnd(this);
    }

    int inflate(int flush) {
        return ::inflate(this, flush);
    }
};

ZipReader::ZipReader(const char *filename)
    : DataReader(filename), f(0), data(0), datalen(0), current_pos(0)
{
    // open file
    f = fopen(filename, "rb");
    if (!f) {
        throw ZipReaderException("Cannot open package.");
    }

    read_directory();
}

ZipReader::~ZipReader() {
    fclose(f);
    delete_data();
}

size_t ZipReader::get_size() const {
    return datalen;
}

void ZipReader::reset() const {
    current_pos = 0;
}

void ZipReader::set(size_t pos) const {
    if (datalen) {
        if (pos > datalen - 1) {
            pos = datalen - 1;
        }
        current_pos = pos;
    } else {
        current_pos = 0;
    }
}

size_t ZipReader::read(void *into, size_t sz) const {
    size_t data_to_read = sz;
    if (current_pos + data_to_read > datalen) {
        data_to_read = datalen - current_pos;
    }
    if (data_to_read) {
        memcpy(into, data + current_pos, data_to_read);
        current_pos += data_to_read;
    }

    return data_to_read;
}

DataReader &ZipReader::extract(std::string filename) {
    std::replace(filename.begin(), filename.end(), '\\', '/');
    const File& file = get_file(filename);

    if ((file.flags & 0x0001) != 0) {
        throw ZipReaderException("Encrypted ZIP entries are not supported: " + filename);
    }
    if (file.compression_method != 0 && file.compression_method != 8) {
        throw ZipReaderException("Unsupported ZIP compression method: " + filename);
    }

    // get file header
    fseek(f, file.ofs, SEEK_SET);
    size_t sz = fread(buffer, 1, 30, f);
    if (sz != 30) {
        throw_inflate_failed(filename);
    }
    if (memcmp(buffer, "PK\003\004", 4)) {
        throw_inflate_failed(filename);
    }
    const size_t len = little_endian_16(buffer + 26);
    const size_t xln = little_endian_16(buffer + 28);

    // prepare to extract
    size_t curpos = 0;
    delete_data();
    data = new unsigned char[file.sz];
    if (!data) {
        throw ZipReaderException("Cannot allocate memory.");
    }
    datalen = file.sz;

    // extract
    fseek(f, file.ofs + 30 + len + xln, SEEK_SET);
    if (file.compression_method == 0) {
        if (file.compressed_sz != file.sz) {
            throw_inflate_failed(filename);
        }

        // plain copy
        size_t total_size = file.sz;
        while (total_size) {
            const size_t c = std::min(total_size, sizeof outbuf);
            sz = fread(data + curpos, 1, c, f);
            if (sz != c) {
                throw_inflate_failed(filename);
            }
            curpos += c;
            total_size -= c;
        }
    } else {
        // uncompress
        ZStream z;
        int status = Z_OK;
        size_t compressed_remaining = file.compressed_sz;
        while (compressed_remaining != 0 && status == Z_OK) {
            z.next_in = buffer;
            const size_t input_size = std::min(compressed_remaining, sizeof buffer);
            z.avail_in = static_cast<uInt>(fread(z.next_in, 1, input_size, f));
            if (z.avail_in != input_size) {
                throw_inflate_failed(filename);
            }
            compressed_remaining -= input_size;

            while (z.avail_in && status == Z_OK) {
                z.next_out = outbuf;
                z.avail_out = sizeof outbuf;
                status = z.inflate(Z_NO_FLUSH);
                const size_t c = sizeof outbuf - z.avail_out;
                if (curpos + c > file.sz) {
                    throw_inflate_failed(filename);
                }
                memcpy(data + curpos, outbuf, c);
                curpos += c;
            }
        }

        if (status != Z_STREAM_END || curpos != file.sz) {
            const std::string detail = z.msg ? z.msg : "invalid compressed data";
            throw_inflate_failed(filename + " (" + detail + ")");
        }
    }

    const std::uint32_t actual_crc = static_cast<std::uint32_t>(
        crc32(0L, reinterpret_cast<const Bytef *>(data), static_cast<uInt>(datalen)));
    if (actual_crc != file.crc) {
        throw ZipReaderException("CRC check failed: " + filename);
    }

    return *this;
}

const ZipReader::Files& ZipReader::get_files() const {
    return files;
}

void ZipReader::read_directory() {
    if (fseek(f, 0, SEEK_END) != 0) throw_corrupt_file(get_filename());
    const long archive_length = ftell(f);
    if (archive_length < 22) throw_corrupt_file(get_filename());

    constexpr size_t MaximumEndRecordSize = 22 + 65535;
    const size_t tail_size = std::min(static_cast<size_t>(archive_length), MaximumEndRecordSize);
    if (fseek(f, archive_length - static_cast<long>(tail_size), SEEK_SET) != 0) {
        throw_corrupt_file(get_filename());
    }

    std::vector<unsigned char> tail(tail_size);
    if (fread(tail.data(), 1, tail.size(), f) != tail.size()) {
        throw_corrupt_file(get_filename());
    }

    size_t end_record_pos = tail.size();
    for (size_t pos = tail.size() - 22 + 1; pos-- > 0;) {
        if (memcmp(tail.data() + pos, "PK\005\006", 4) == 0) {
            const size_t comment_size = little_endian_16(tail.data() + pos + 20);
            if (pos + 22 + comment_size == tail.size()) {
                end_record_pos = pos;
                break;
            }
        }
    }
    if (end_record_pos == tail.size()) throw_corrupt_file(get_filename());

    const unsigned char *end_record = tail.data() + end_record_pos;
    if (little_endian_16(end_record + 4) != 0 ||
        little_endian_16(end_record + 6) != 0 ||
        little_endian_16(end_record + 8) != little_endian_16(end_record + 10)) {
        throw ZipReaderException("Multi-volume ZIP archives are not supported.");
    }

    const size_t c_d_entries = little_endian_16(end_record + 10);
    const std::uint32_t c_d_pos = little_endian_32(end_record + 16);
    if (c_d_entries == 0xffff || c_d_pos == 0xffffffffU) {
        throw ZipReaderException("ZIP64 archives are not supported.");
    }
    if (fseek(f, static_cast<long>(c_d_pos), SEEK_SET) != 0) {
        throw_corrupt_file(get_filename());
    }

    for (size_t i = 0; i < c_d_entries; i++) {
        const size_t sz = fread(buffer, 1, 46, f);
        if (sz != 46 || memcmp(buffer, "PK\001\002", 4)) throw_corrupt_file(get_filename());

        File entry;
        entry.flags = little_endian_16(buffer + 8);
        entry.compression_method = little_endian_16(buffer + 10);
        entry.crc = little_endian_32(buffer + 16);
        entry.compressed_sz = little_endian_32(buffer + 20);
        entry.sz = little_endian_32(buffer + 24);
        const size_t len = little_endian_16(buffer + 28);
        const size_t xln = little_endian_16(buffer + 30);
        const size_t cmt = little_endian_16(buffer + 32);
        entry.ofs = little_endian_32(buffer + 42);

        if (entry.compressed_sz == 0xffffffffU || entry.sz == 0xffffffffU ||
            entry.ofs == 0xffffffffU) {
            throw ZipReaderException("ZIP64 archives are not supported.");
        }

        std::vector<char> name(len);
        if (fread(name.data(), 1, len, f) != len) throw_corrupt_file(get_filename());
        if (!name.empty()) {
            entry.filename.assign(name.data(), name.size());
        }
        std::replace(entry.filename.begin(), entry.filename.end(), '\\', '/');

        if (xln + cmt != 0 && fseek(f, static_cast<long>(xln + cmt), SEEK_CUR) != 0) {
            throw_corrupt_file(get_filename());
        }
        files.push_back(entry);
    }
}

void ZipReader::throw_corrupt_file(const std::string& msg) {
    throw ZipReaderException("Corrupt package file: " + msg);
}

void ZipReader::throw_inflate_failed(const std::string& msg) {
    throw ZipReaderException("Inflate failed: " + msg);
}

const ZipReader::File& ZipReader::get_file(const std::string& filename) {
    for (Files::iterator it = files.begin(); it != files.end(); it++) {
        const File& file = *it;
        if (file.filename == filename) {
            return file;
        }
    }

    throw ZipReaderException("File " + filename + " not found in package");
}

void ZipReader::delete_data() {
    if (data) {
        delete[] data;
        data = 0;
        datalen = 0;
        current_pos = 0;
    }
}
