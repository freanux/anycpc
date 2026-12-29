#include "DSK.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <random>

namespace {

namespace fs = std::filesystem;
constexpr size_t DskHeaderSize = 256;
constexpr char DiskCreatorName[] = "AnyCPC        ";

class DiskSaveFile {
public:
    explicit DiskSaveFile(const std::string& filename) : target(filename) {
        if (target.filename().empty()) {
            throw DSKException("Invalid disk image filename.");
        }
        std::error_code error;
        if (fs::is_symlink(fs::symlink_status(target, error))) {
            target = fs::canonical(target, error);
            if (error) {
                throw DSKException("Cannot resolve disk image symlink: " + error.message());
            }
        }
        const auto status = fs::status(target, error);
        if (error && error != std::errc::no_such_file_or_directory) {
            throw DSKException("Cannot inspect disk image: " + error.message());
        }
        if (fs::exists(status) && !fs::is_regular_file(status)) {
            throw DSKException("Disk image destination is not a regular file.");
        }
        permissions = status.permissions();

        // Reserve a private filename on the target filesystem without
        // opening or truncating any existing image or temporary file.
        std::random_device random;
        for (int attempt = 0; attempt < 32; ++attempt) {
            auto candidate = target.parent_path() / (".anycpc-dsk-" + std::to_string(random()));
            temp_file = candidate / "image";
            const auto temp_filename = temp_file.string();
            if (!fs::create_directory(candidate, error)) {
                if (error && error != std::errc::file_exists) {
                    throw DSKException("Cannot create temporary disk image directory: " + error.message());
                }
                continue;
            }
            temp_directory = std::move(candidate);
            file = fopen(temp_filename.c_str(), "wb");
            if (!file) {
                cleanup();
                throw DSKException("Cannot open temporary disk image.");
            }
            return;
        }
        throw DSKException("Cannot reserve a temporary disk image.");
    }

    DiskSaveFile(const DiskSaveFile&) = delete;
    DiskSaveFile& operator=(const DiskSaveFile&) = delete;

    ~DiskSaveFile() {
        if (file) {
            fclose(file);
        }
        cleanup();
    }

    void write(const void *data, size_t size) {
        if (fwrite(data, 1, size, file) != size) {
            throw DSKException("Cannot write disk image.");
        }
    }

    void replace_target() {
        const int close_result = fclose(file);
        file = nullptr;
        if (close_result != 0) {
            throw DSKException("Cannot finish writing disk image.");
        }

        std::error_code error;
        if (permissions != fs::perms::unknown) {
            fs::permissions(temp_file, permissions, error);
            if (error) {
                throw DSKException("Cannot preserve disk image permissions: " + error.message());
            }
        }

        fs::rename(temp_file, target, error);
        if (error) {
            throw DSKException("Cannot replace disk image: " + error.message());
        }
    }

private:
    void cleanup() noexcept {
        std::error_code error;
        fs::remove(temp_file, error);
        fs::remove(temp_directory, error);
    }

    fs::path target;
    fs::path temp_directory;
    fs::path temp_file;
    fs::perms permissions = fs::perms::unknown;
    FILE *file = nullptr;
};

} // namespace

static const DSK::geometry_t geometries[] = {
    { 9, 1, 40, 78, 0x00, { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
    { 9, 1, 40, 78, 0xe5, { 0x41, 0x46, 0x42, 0x47, 0x43, 0x48, 0x44, 0x49, 0x45 } },
    { 9, 1, 40, 78, 0xe5, { 0xc1, 0xc6, 0xc2, 0xc7, 0xc3, 0xc8, 0xc4, 0xc9, 0xc5 } },
    { 8, 1, 40, 78, 0xe5, { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x00 } },
    { 9, 2, 80, 42, 0xe5, { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09 } }
};

DSK::DSK(const DataReader& data)
    : filename(data.get_filename()), write_protected(false), modified(false), partial_loaded(false)
{
    open_disk(data);
}

DSK::DSK(const DataReader& data, bool write_protected)
    : filename(data.get_filename()), write_protected(write_protected), modified(false), partial_loaded(false)
{
    open_disk(data);
}

DSK::DSK(const char *filename, Format format_type)
    : filename(filename), write_protected(false), modified(false), partial_loaded(false)
{
    init_disk();
    format(&geometries[format_type]);
}

DSK::DSK(const char *filename, const geometry_t *geom)
    : filename(filename), write_protected(false), modified(false), partial_loaded(false)
{
    init_disk();
    format(geom);
}

DSK::~DSK() {
    close_disk();
}

void DSK::save() {
    if (!modified) {
        return;
    }

    DiskSaveFile output(filename);
    const auto header = write_image([&output](const void *data, size_t size) { output.write(data, size); });
    output.replace_target();
    dsk_header = header;
    modified = false;
}

std::vector<byte> DSK::serialize() const {
    std::vector<byte> bytes;
    write_image([&bytes](const void *data, size_t size) {
        const auto* start = static_cast<const byte*>(data);
        bytes.insert(bytes.end(), start, start + size);
    });
    return bytes;
}

template<typename Write>
DSK::dsk_header_t DSK::write_image(Write write) const {
    static_assert(sizeof(dsk_header_t) == DskHeaderSize);
    static_assert(sizeof(DiskCreatorName) - 1 == sizeof(dsk_header_t::creator));
    static_assert(offsetof(dsk_track_t, data) == DskHeaderSize);
    auto header = dsk_header;
    memcpy(header.creator, DiskCreatorName, sizeof(header.creator));
    write(&header, DskHeaderSize);

    if (image_type != ImageTypeStandard && image_type != ImageTypeExtended) {
        throw DSKException("Unsupported disk image type.");
    }
    const int standard_track_size = (header.track_size_hi << 8) | header.track_size_lo;
    for (byte cylinder = 0; cylinder < header.num_tracks; ++cylinder) {
        for (byte side = 0; side < header.num_sides; ++side) {
            const int track_size = image_type == ImageTypeExtended
                ? header.track_size_table[cylinder * header.num_sides + side] * 256
                : standard_track_size;
            if (track_size == 0) {
                continue;
            }

            const auto& track = tracks[cylinder][side];
            write(&track, DskHeaderSize);
            const size_t payload_size = track_size - DskHeaderSize;
            if (payload_size > 0) {
                write(track.data, payload_size);
            }
        }
    }

    return header;
}

void DSK::format(Format format_type) {
    format(&geometries[format_type]);
}

void DSK::format(const geometry_t *geom) {
    if (!geom) {
        throw DSKException("Invalid geometry.");
    }
    if (geom->num_sides < 1 || geom->num_sides > SideMax) {
        throw DSKException("Invalid sides argument.");
    }
    if (geom->num_tracks < 1 || geom->num_tracks > TrackMax) {
        throw DSKException("Invalid tracks argument.");
    }
    if (geom->num_sectors < 1 || geom->num_sectors > 9) {
        throw DSKException("Invalid sectors argument.");
    }
    if (write_protected) {
        throw DSKException("Disk ist write protected.");
    }

    // create disk
    close_disk();
    image_type = ImageTypeExtended;
    memcpy(dsk_header.creator, DiskCreatorName, sizeof(dsk_header.creator));
    memcpy(dsk_header.header, "EXTENDED CPC DSK File\r\nDisk-Info\r\n", 34);
    dsk_header.num_sides = geom->num_sides;
    dsk_header.num_tracks = geom->num_tracks;

    // create size table
    const int track_count = dsk_header.num_tracks * dsk_header.num_sides;
    memset(dsk_header.track_size_table, 0, sizeof(dsk_header.track_size_table));
    for (int i = 0; i < track_count; ++i) {
        dsk_header.track_size_table[i] = 19;
    }
    dsk_header.track_size_hi = 0;
    dsk_header.track_size_lo = 0;

    // create tracks
    int table_pos = 0;
    for (byte track = 0; track < dsk_header.num_tracks; track++) {
        for (byte side = 0; side < dsk_header.num_sides; side++) {
            memset(tracks[track][side].next_read_copy, 0, sizeof(tracks[track][side].next_read_copy));
            memcpy(&tracks[track][side].track_header, "Track-Info\r\n", 12);
            tracks[track][side].filler_byte = geom->filler_byte;
            tracks[track][side].gap3 = geom->gap3;
            tracks[track][side].number_of_sectors = geom->num_sectors;
            tracks[track][side].sector_size = 2;
            tracks[track][side].side_number = side;
            tracks[track][side].track_number = track;
            memset(tracks[track][side].unused1, 0, 4);
            memset(tracks[track][side].unused2, 0, 2);
            for (int sector = 0; sector < 29; sector++) {
                memset(&tracks[track][side].sectors[sector], 0, sizeof(dsk_sector_t));
                tracks[track][side].sectors[sector].sector_size_hi = 2;
                tracks[track][side].sectors[sector].sector_size_lo = 0;
            }
            for (int sector = 0; sector < geom->num_sectors; sector++) {
                tracks[track][side].sectors[sector].C = track;
                tracks[track][side].sectors[sector].H = side;
                tracks[track][side].sectors[sector].R = geom->R[sector];
                tracks[track][side].sectors[sector].N = 2;
            }
            int new_length = ((dsk_header.track_size_table[table_pos] << 8) - 256);
            tracks[track][side].data = new byte[new_length];
            memset(tracks[track][side].data, geom->filler_byte, new_length);
            table_pos++;
        }
    }

    // set modified flag
    modified = true;
}

bool DSK::is_write_protected() const {
    return write_protected;
}

void DSK::set_write_protected(bool state) {
    write_protected = state;
}

bool DSK::is_modified() const {
    return modified;
}

int DSK::get_track_count() const {
    return dsk_header.num_tracks;
}

int DSK::get_side_count() const {
    return dsk_header.num_sides;
}

size_t DSK::get_track_size(int track, int side) const {
    if (track < 0 || track >= dsk_header.num_tracks ||
        side < 0 || side >= dsk_header.num_sides || !tracks[track][side].data) {
        return 0;
    }

    if (image_type == ImageTypeExtended) {
        const int table_index = track * dsk_header.num_sides + side;
        const int size = (dsk_header.track_size_table[table_index] << 8) - 256;
        return size > 0 ? static_cast<size_t>(size) : 0;
    }
    if (image_type == ImageTypeStandard) {
        const int size = (dsk_header.track_size_hi << 8) + dsk_header.track_size_lo - 256;
        return size > 0 ? static_cast<size_t>(size) : 0;
    }
    return 0;
}

const byte *DSK::get_track_data(int track, int side) const {
    return get_track_size(track, side) != 0 ? tracks[track][side].data : nullptr;
}

bool DSK::write_track_byte(
    int track, int side, size_t offset, byte value)
{
    const size_t track_size = get_track_size(track, side);
    if (write_protected || offset >= track_size || !tracks[track][side].data) {
        return false;
    }

    tracks[track][side].data[offset] = value;
    modified = true;
    return true;
}

DSK::TrackSector DSK::get_track_sector(int track, int side, size_t offset) const {
    if (get_track_size(track, side) == 0) {
        return {-1, 0};
    }

    const dsk_track_t& track_data = tracks[track][side];
    size_t sector_begin = 0;
    for (int sector = 0; sector < track_data.number_of_sectors; ++sector) {
        size_t sector_size = stored_sector_size(track_data, sector);
        if (sector_size == 0) {
            sector_size = static_cast<size_t>(track_data.sector_size) * 256;
        }
        if (offset < sector_begin + sector_size) {
            return {sector, track_data.sectors[sector].R};
        }
        sector_begin += sector_size;
    }
    const int last = track_data.number_of_sectors - 1;
    return last >= 0 ? TrackSector{last, track_data.sectors[last].R} : TrackSector{-1, 0};
}

int DSK::get_track_sector_index(int track, int side, size_t offset) const {
    return get_track_sector(track, side, offset).index;
}

byte DSK::get_track_sector_id(int track, int side, size_t offset) const {
    return get_track_sector(track, side, offset).id;
}

void DSK::init_disk() {
    memset(&dsk_header, 0, sizeof(dsk_header));
    memset(&tracks, 0, sizeof(tracks));
}

void DSK::open_disk(const DataReader& data) {
    init_disk();

    if (data.read(&dsk_header, sizeof(dsk_header)) != sizeof(dsk_header) ||
        dsk_header.num_tracks > TrackMax || dsk_header.num_sides < 1 || dsk_header.num_sides > SideMax) {
        throw DSKException("Invalid disk geometry.");
    }

    if (memcmp(dsk_header.header, "EXTENDED", 8) == 0) {
        image_type = ImageTypeExtended;
    } else if (memcmp(dsk_header.header, "MV - CPC", 8) == 0) {
        image_type = ImageTypeStandard;
    } else {
        throw DSKException("Wrong disk image.");
    }

    const bool extended = image_type == ImageTypeExtended;
    const int standard_track_size = (dsk_header.track_size_hi << 8) | dsk_header.track_size_lo;
    if (!extended && standard_track_size < static_cast<int>(DskHeaderSize)) {
        throw DSKException("Invalid standard DSK track size.");
    }

    try {
        for (byte cylinder = 0; cylinder < dsk_header.num_tracks; ++cylinder) {
            for (byte side = 0; side < dsk_header.num_sides; ++side) {
                const int track_size = extended
                    ? dsk_header.track_size_table[cylinder * dsk_header.num_sides + side] * 256
                    : standard_track_size;
                if (track_size == 0) {
                    continue;
                }

                auto& track = tracks[cylinder][side];
                const size_t header_size = data.read(&track, DskHeaderSize);
                if (!extended && (header_size == 0 ||
                    (header_size == DskHeaderSize && memcmp(track.track_header, "Track-Info", 10) != 0))) {
                    // Legacy standard images can declare more cylinders than they contain.
                    // Discard any side already read from the incomplete cylinder.
                    for (byte head = 0; head < dsk_header.num_sides; ++head) {
                        delete[] tracks[cylinder][head].data;
                        tracks[cylinder][head] = {};
                    }
                    dsk_header.num_tracks = cylinder;
                    partial_loaded = true;
                    return;
                }
                if (header_size != DskHeaderSize) {
                    throw DSKException("Truncated disk image track header.");
                }
                if (memcmp(track.track_header, "Track-Info", 10) != 0 || track.number_of_sectors > 29) {
                    throw DSKException("Invalid disk image track header.");
                }

                const size_t payload_size = track_size - DskHeaderSize;
                auto payload = std::make_unique<byte[]>(payload_size);
                if (data.read(payload.get(), payload_size) != payload_size) {
                    throw DSKException("Truncated disk image track data.");
                }
                track.data = payload.release();

                if (!extended) {
                    if (track.number_of_sectors == 0) {
                        track.number_of_sectors = 9;
                        track.sector_size = 2;
                    }
                    for (int sector = 0; sector < track.number_of_sectors; ++sector) {
                        track.sectors[sector].sector_size_hi = track.sector_size;
                    }
                }
            }
        }
    } catch (...) {
        close_disk();
        throw;
    }
}

void DSK::close_disk() {
    for (byte track = 0; track < TrackMax; track++) {
        for (byte side = 0; side < SideMax; side++) {
            if (tracks[track][side].data) {
                delete[] tracks[track][side].data;
                tracks[track][side].data = 0;
            }
        }
    }
}

size_t DSK::stored_sector_size(const dsk_track_t& track, int sector) const {
    const auto& id = track.sectors[sector];
    if (image_type == ImageTypeExtended) {
        return (id.sector_size_hi << 8) | id.sector_size_lo;
    }
    return id.sector_size_hi <= 7 ? (size_t{128} << id.sector_size_hi) | id.sector_size_lo : 0;
}

bool DSK::set_data_buffer(byte track, byte side, byte sector, bool writing, byte **buffer_start_ptr,
                          byte **buffer_end_ptr, size_t& write_copies) {
    const size_t track_size = get_track_size(track, side);
    if (!track_size || sector >= tracks[track][side].number_of_sectors) {
        return false;
    }
    auto& track_data = tracks[track][side];
    size_t offset = 0;
    for (int index = 0; index < sector; ++index) {
        offset += stored_sector_size(track_data, index);
    }
    const size_t length = stored_sector_size(track_data, sector);
    if (!length || offset > track_size || length > track_size - offset) {
        return false;
    }
    size_t transfer_length = length;
    write_copies = 1;
    const byte size_code = track_data.sectors[sector].N;
    if (image_type == ImageTypeExtended && size_code <= 7) {
        const size_t nominal = size_t{128} << size_code;
        if (length > nominal && length % nominal == 0) {
            const size_t copies = length / nominal;
            transfer_length = nominal;
            if (writing) {
                write_copies = copies;
            } else {
                word& next_copy = track_data.next_read_copy[sector];
                offset += next_copy * nominal;
                next_copy = (next_copy + 1) % copies;
            }
        }
    }
    *buffer_start_ptr = track_data.data + offset;
    *buffer_end_ptr = *buffer_start_ptr + transfer_length;
    return true;
}

bool DSK::can_format_track(int track, int side, byte size_code, byte count) const {
    if (track < 0 || track >= dsk_header.num_tracks || side < 0 || side >= dsk_header.num_sides ||
        size_code > 7 || count == 0 || count > 29) {
        return false;
    }
    const size_t length = (size_t{128} << size_code) * count;
    return image_type == ImageTypeExtended ? length <= 254 * 256 : length <= get_track_size(track, side);
}

void DSK::format_track(int track, int side, byte size_code, byte count, byte gap, byte filler, const byte *ids) {
    auto& track_data = tracks[track][side];
    const size_t sector_size = size_t{128} << size_code;
    const size_t length = sector_size * count;
    if (image_type == ImageTypeExtended) {
        const size_t blocks = (length + 255) / 256;
        auto storage = std::make_unique<byte[]>(blocks * 256);
        memset(storage.get(), filler, length);
        delete[] track_data.data;
        track_data.data = storage.release();
        dsk_header.track_size_table[track * dsk_header.num_sides + side] = static_cast<byte>(blocks + 1);
    } else {
        memset(track_data.data, filler, get_track_size(track, side));
    }

    memcpy(track_data.track_header, "Track-Info\r\n", 12);
    track_data.track_number = static_cast<byte>(track);
    track_data.side_number = static_cast<byte>(side);
    track_data.sector_size = size_code;
    track_data.number_of_sectors = count;
    track_data.gap3 = gap;
    track_data.filler_byte = filler;
    memset(track_data.next_read_copy, 0, sizeof(track_data.next_read_copy));
    for (byte index = 0; index < count; ++index) {
        auto& sector = track_data.sectors[index];
        memcpy(&sector.C, ids + index * 4, 4);
        sector.ST1 = 0;
        sector.ST2 = 0;
        sector.sector_size_lo = image_type == ImageTypeExtended ? static_cast<byte>(sector_size) : 0;
        sector.sector_size_hi = image_type == ImageTypeExtended ? static_cast<byte>(sector_size >> 8) : size_code;
    }
    modified = true;
}
