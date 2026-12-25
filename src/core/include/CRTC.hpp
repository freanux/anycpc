#ifndef _CRTC_HPP_
#define _CRTC_HPP_

#include <array>

#include "Types.hpp"
#include "VDU.hpp"
#include "Memory.hpp"
#include "GateArray.hpp"
#include "Z80.hpp"

class CRTC {
    friend class CPC;

private:
    CRTC(const CRTC&);
    CRTC& operator=(const CRTC&);

public:
    static const int VideoWidth;
    static const int VideoHeight;

    enum Type : byte { TypeUM6845 = 0, TypeUM684R, TypeMC6845 };

    CRTC(VDU& vdu, Memory& memory, GateArray& gatearray, Z80& z80);

    void reset();
    void set_crtc_type(Type type);
    void write_register(byte reg, byte value);

private:
    struct DisplayTiming {
        bool vertical_display = false;
        bool horizontal_window = false;
        bool horizontal_output_enabled = false;

        bool displays_pixels() const {
            return vertical_display && horizontal_window && horizontal_output_enabled;
        }
    };

    enum class Type0LastLine : byte { None, MatchedAtC0, Confirmed, ForcedAdjustment };
    enum class Type0VSyncStart : byte { None, HalfLine, NextRaster };
    enum class VSyncClock : byte { LineStart, PartialLine, HalfLine };
    enum class PixelSource { Screen, Border, Black };
    enum class VideoWriteKind { None, Register, ScreenMode };

    struct PendingVideoWrite {
        VideoWriteKind kind = VideoWriteKind::None;
        byte reg = 0;
        byte value = 0;
        byte dot = 0;
    };

    struct VideoStatus {
        byte character;
        word video_address;
        bool hsync_active;
        bool vertical_blanking_active;
        byte hsync_count;
        byte blanking_hsync_count;
    };

    static constexpr int DotsPerCharacter = 16;
    static constexpr int DotsPerVideoByte = 8;
    static constexpr int EarlyVideoWriteDot = 4;
    static constexpr int LateVideoWriteDot = 8;
    static constexpr int VerticalBlankingHSyncEdges = 26;

    VDU& vdu;
    Memory& memory;
    GateArray& gatearray;
    Z80& z80;

    word programmed_start_address;
    word next_scan_address_latch;
    word scan_start_address;
    word video_fetch_address;
    word video_raster_offset;
    byte character_counter;       // C0: character within the scanline.
    word character_row_counter;   // C4: character row within the CRTC frame.
    word raster_counter;          // C9: raster within the character row.
    word hsync_width;
    word hsync_width_counter;
    word vsync_width;
    word vsync_width_counter;
    VSyncClock vsync_clock;
    bool monitor_hsync_active;
    bool crtc_vsync_active;
    bool vertical_adjustment_active;
    bool character_row_advance_pending;
    bool frame_restart_pending;
    bool raster_reset_pending;
    bool end_vsync_pending;
    word previous_line_end_c0;
    word latched_vertical_adjustment;
    bool vsync_row_matched;
    bool raster_limit_matched;
    Type0LastLine type0_last_line;
    Type0VSyncStart type0_vsync_start;
    bool vertical_counters_frozen;
    bool character_row_advanced_early;
    bool short_line_extended;
    bool odd_field;
    bool next_field_odd;
    bool odd_raster_address;
    bool interlaced_video_addressing;
    bool interlace_extra_line_active;
    bool vertical_border_active;
    bool split_vertical_border;
    bool split_horizontal_border;
    bool gate_array_vsync_active;
    bool hsync_ended_in_vsync_line;
    bool vsync_end_at_hsync_pending;
    byte display_start_age;
    byte display_end_age;
    byte vertical_adjustment_counter;
    bool type1_status_border;
    bool vsync_at_half_line;
    bool type1_rfd;
    bool type1_reload_start_address;
    bool type1_pending_rfd;
    bool type2_last_line;
    bool type2_last_row_at_scan_start;
    bool type2_previous_last_line;
    bool type2_last_line_management;
    bool type2_reload_scan_address;
    bool type2_repeat_first_raster;
    bool type2_ghost_vsync;
    bool type2_hsync_ended_this_character;
    byte type2_interlace_raster;
    byte hsync_age_in_characters;
    byte vertical_blanking_end_dot;
    byte screen_mode_latch_dot;
    byte screen_mode_before_latch;
    PendingVideoWrite pending_video_write;
    byte selected_register;
    byte crtc_type;
    byte registers[18];
    static const byte register_read_masks[18][3];
    static const byte register_write_masks[18][3];

    bool crtc_hsync_active;
    byte blanking_hsync_edges_left;
    DisplayTiming current_display;
    DisplayTiming next_display;

    static constexpr int CharactersPerVideoBank = 1 << 10;
    static constexpr int VideoBankSelectBit = 12;
    static constexpr int VideoBankCount = 4;
    // Keep MA12–13 in place so the character clock only needs one index mask.
    static constexpr int VideoAddressIndexMask =
        ((VideoBankCount - 1) << VideoBankSelectBit) | (CharactersPerVideoBank - 1);
    static constexpr int VideoAddressTableSize = VideoAddressIndexMask + 1;
    static const std::array<word, VideoAddressTableSize> initial_video_addresses;
    const std::array<word, VideoAddressTableSize> video_address_lookup;

    word video_address_for_character() const {
        const int ma = scan_start_address + character_counter;
        return video_address_lookup[ma & VideoAddressIndexMask] | video_raster_offset;
    }
    VideoStatus video_status() const;

    void select_register(byte value);
    byte read_selected_register() const;
    void write_timed_register(byte reg, byte value, byte dot);
    void write_screen_mode(byte mode, byte dot);
    void apply_video_write();
    void draw_pixels(int start, int end, PixelSource source);
    void draw_display_span(int start, int end);
    template<Type Timings = TypeUM6845>
    void draw_character_with_timed_writes();
    void draw_whole_character();
    void clock_gate_array_interrupts(bool count_vsync_edge);
    void start_dot_timed_hsync(bool keep_counter);
    void end_dot_timed_hsync(int dot);
    void end_monitor_hsync(int dot);
    void latch_screen_mode_at_dot(int dot);
    void update_horizontal_display_with_skew();
    void update_type0_display_for_next_character(bool end_of_scan);
    void update_vertical_border_and_field_parity();
    void update_monitor_frame_from_gate_array_vsync();
    void freeze_vertical_counters();
    void advance_type0_c4_at_line_start();
    void update_type0_last_line();
    void finish_type0_vertical_scan();
    void advance_type0_vertical_position();
    word type0_raster_address() const;
    bool type0_raster_matches() const;
    void schedule_type0_vsync(bool from_register_write);
    void start_vsync(VSyncClock clock = VSyncClock::LineStart);
    void clock_vsync();
    void update_type1_states(int character_ticks);
    void finish_type1_scan(bool adjustment_requested);
    void update_type1_vertical_display();
    void compare_type1_vsync(bool from_register_write);
    void write_type1_interlace(byte value);
    bool type1_raster_matches() const;
    bool clock_vertical_adjustment();
    void update_type2_states(int character_ticks);
    void finish_type2_scan();
    void sample_type2_video_address();
    void update_type2_last_line_on_write(bool raster_changed);
    void end_type2_hsync();
    void compare_type2_vsync(bool from_register_write);
    void start_type2_vsync(VSyncClock clock, bool inhibited);
    void update_states(int t_states);
    void latch_horizontal_display_registers();
};

#endif
