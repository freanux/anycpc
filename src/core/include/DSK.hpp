#ifndef _DSK_HPP_
#define _DSK_HPP_

#include "Types.hpp"
#include "Exception.hpp"
#include "DataReader.hpp"

#include <cstddef>
#include <vector>

class DSKException : public Exception {
public:
    DSKException(const char *msg) : Exception(msg) { }
    DSKException(const std::string& msg) : Exception(msg) { }
};

class DSK {
    friend class FDC;

private:
    DSK(const DSK&);
    DSK& operator=(const DSK&);

public:
    enum Format {
        FormatUnformatted,
        FormatSystem,
        FormatData,
        FormatIBM,
        FormatVortex
    };

    typedef struct {
        byte num_sectors;
        byte num_sides;
        byte num_tracks;
        byte gap3;
        byte filler_byte;
        byte R[9];
    } geometry_t;

    DSK(const DataReader& data);
    DSK(const DataReader& data, bool write_protected);
    DSK(const char *filename, Format format_type);
    DSK(const char *filename, const geometry_t *geom);
    ~DSK();

    void save();
    std::vector<byte> serialize() const;
    void format(Format format_type);
    void format(const geometry_t *geom);
    bool is_write_protected() const;
    void set_write_protected(bool state);
    bool is_modified() const;
    int get_track_count() const;
    int get_side_count() const;
    size_t get_track_size(int track, int side) const;
    const byte *get_track_data(int track, int side) const;
    bool write_track_byte(int track, int side, size_t offset, byte value);
    int get_track_sector_index(int track, int side, size_t offset) const;
    struct TrackSector {
        int index;
        byte id;
    };
    TrackSector get_track_sector(int track, int side, size_t offset) const;
    byte get_track_sector_id(int track, int side, size_t offset) const;

private:
    enum ImageType {
        ImageTypeNone = 0,
        ImageTypeUndefined,
        ImageTypeStandard,
        ImageTypeExtended
    };

    typedef struct {
        unsigned char header[34];
        unsigned char creator[14];
        byte num_tracks;
        byte num_sides;
        byte track_size_lo;
        byte track_size_hi;
        byte track_size_table[204];
    } dsk_header_t;

    typedef struct {
        byte C;
        byte H;
        byte R;
        byte N;
        byte ST1;
        byte ST2;
        byte sector_size_lo;
        byte sector_size_hi;
    } dsk_sector_t;

    typedef struct {
        unsigned char track_header[12];
        unsigned char unused1[4];
        byte track_number;
        byte side_number;
        unsigned char unused2[2];
        byte sector_size;
        byte number_of_sectors;
        byte gap3;
        byte filler_byte;
        dsk_sector_t sectors[29];
        byte *data;
        word next_read_copy[29];
    } dsk_track_t;

    static const int TrackMax = 102;
    static const int SideMax = 2;

    std::string filename;
    bool write_protected;
    bool modified;
    bool partial_loaded;

    ImageType image_type;
    dsk_header_t dsk_header;
    dsk_track_t tracks[TrackMax][SideMax];

    template<typename Write>
    dsk_header_t write_image(Write write) const;
    void init_disk();
    void open_disk(const DataReader& data);
    void close_disk();
    size_t stored_sector_size(const dsk_track_t& track, int sector) const;
    bool set_data_buffer(byte track, byte side, byte sector, bool writing, byte **buffer_start_ptr,
                         byte **buffer_end_ptr, size_t& write_copies);
    bool can_format_track(int track, int side, byte size_code, byte count) const;
    void format_track(int track, int side, byte size_code, byte count, byte gap, byte filler, const byte *ids);
};

#endif
