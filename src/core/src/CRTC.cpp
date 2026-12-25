#include "CRTC.hpp"

#include <algorithm>

const int CRTC::VideoWidth = VDU::ScreenWidth;
const int CRTC::VideoHeight = VDU::ScreenHeight / 2;

// Columns are CRTC types 0 through 2.
const byte CRTC::register_read_masks[18][3] = {
    {0x00, 0x00, 0x00}, // R0
    {0x00, 0x00, 0x00}, // R1
    {0x00, 0x00, 0x00}, // R2
    {0x00, 0x00, 0x00}, // R3
    {0x00, 0x00, 0x00}, // R4
    {0x00, 0x00, 0x00}, // R5
    {0x00, 0x00, 0x00}, // R6
    {0x00, 0x00, 0x00}, // R7
    {0x00, 0x00, 0x00}, // R8
    {0x00, 0x00, 0x00}, // R9
    {0x00, 0x00, 0x00}, // R10
    {0x00, 0x00, 0x00}, // R11
    {0xff, 0x00, 0x00}, // R12
    {0xff, 0x00, 0x00}, // R13
    {0xff, 0xff, 0xff}, // R14
    {0xff, 0xff, 0xff}, // R15
    {0xff, 0x3f, 0x3f}, // R16
    {0xff, 0xff, 0xff}, // R17
};

const byte CRTC::register_write_masks[18][3] = {
    {0xff, 0xff, 0xff}, // R0
    {0xff, 0xff, 0xff}, // R1
    {0xff, 0xff, 0xff}, // R2
    {0xff, 0x0f, 0x0f}, // R3
    {0x7f, 0x7f, 0x7f}, // R4
    {0x1f, 0x1f, 0x1f}, // R5
    {0x7f, 0x7f, 0x7f}, // R6
    {0x7f, 0x7f, 0x7f}, // R7
    {0xff, 0x03, 0x03}, // R8
    {0x1f, 0x1f, 0x1f}, // R9
    {0x7f, 0x7f, 0x7f}, // R10
    {0x1f, 0x1f, 0x1f}, // R11
    {0x3f, 0x3f, 0x3f}, // R12
    {0xff, 0xff, 0xff}, // R13
    {0x3f, 0x3f, 0x3f}, // R14
    {0xff, 0xff, 0xff}, // R15
    {0xff, 0xff, 0xff}, // R16
    {0xff, 0xff, 0xff}, // R17
};

constexpr std::array<word, CRTC::VideoAddressTableSize> CRTC::initial_video_addresses = [] {
    std::array<word, VideoAddressTableSize> addresses{};
    // MA12–13 select the 16 KiB bank. MA0–9 select a two-byte character.
    // A11–13 come from the raster counter and A0 selects the byte.
    for (int bank = 0; bank < VideoBankCount; ++bank) {
        for (int character = 0; character < CharactersPerVideoBank; ++character) {
            const int ma = (bank << VideoBankSelectBit) | character;
            addresses[ma] = (bank << 14) | (character << 1);
        }
    }
    return addresses;
}();

CRTC::CRTC(VDU& vdu, Memory& memory, GateArray& gatearray, Z80& z80)
    : vdu(vdu), memory(memory), gatearray(gatearray), z80(z80), video_address_lookup(initial_video_addresses) {
    reset();
    set_crtc_type(TypeUM6845);
}

void CRTC::reset() {
    programmed_start_address = 0;
    next_scan_address_latch = 0;
    scan_start_address = 0;
    video_fetch_address = 0;
    video_raster_offset = 0;
    character_counter = 0;
    character_row_counter = 0;
    raster_counter = 0;
    hsync_width = 0;
    hsync_width_counter = 0;
    vsync_width = 0;
    vsync_width_counter = 0;
    vsync_clock = VSyncClock::LineStart;
    monitor_hsync_active = false;
    crtc_vsync_active = false;
    vertical_adjustment_active = false;
    character_row_advance_pending = false;
    frame_restart_pending = false;
    raster_reset_pending = false;
    end_vsync_pending = false;
    previous_line_end_c0 = 0;
    latched_vertical_adjustment = 0;
    vsync_row_matched = false;
    raster_limit_matched = false;
    type0_last_line = Type0LastLine::None;
    type0_vsync_start = Type0VSyncStart::None;
    vertical_counters_frozen = false;
    character_row_advanced_early = false;
    short_line_extended = false;
    odd_field = false;
    next_field_odd = false;
    odd_raster_address = false;
    interlaced_video_addressing = false;
    interlace_extra_line_active = false;
    vertical_border_active = true;
    split_vertical_border = false;
    split_horizontal_border = false;
    gate_array_vsync_active = false;
    hsync_ended_in_vsync_line = false;
    vsync_end_at_hsync_pending = false;
    display_start_age = 3;
    display_end_age = 3;
    vertical_adjustment_counter = 0;
    type1_status_border = false;
    vsync_at_half_line = false;
    type1_rfd = false;
    type1_reload_start_address = false;
    type1_pending_rfd = false;
    type2_last_line = false;
    type2_last_row_at_scan_start = false;
    type2_previous_last_line = false;
    type2_last_line_management = false;
    type2_reload_scan_address = true;
    type2_repeat_first_raster = false;
    type2_ghost_vsync = false;
    type2_hsync_ended_this_character = false;
    type2_interlace_raster = 0;
    hsync_age_in_characters = 0;
    vertical_blanking_end_dot = 0;
    screen_mode_latch_dot = DotsPerCharacter;
    screen_mode_before_latch = 0;
    pending_video_write = {};
    selected_register = 0;
    std::fill_n(registers, 18, byte{0});

    crtc_hsync_active = false;
    blanking_hsync_edges_left = 0;
    current_display = {};
    next_display = {};
}

void CRTC::set_crtc_type(Type type) {
    crtc_type = type <= TypeMC6845 ? type : TypeUM6845;
    screen_mode_latch_dot = DotsPerCharacter;
}

CRTC::VideoStatus CRTC::video_status() const {
    const bool vertical_blanking_active = blanking_hsync_edges_left != 0;
    return {
        character_counter,
        video_address_for_character(),
        crtc_hsync_active,
        vertical_blanking_active,
        static_cast<byte>(crtc_hsync_active ? hsync_width_counter : 0),
        static_cast<byte>(vertical_blanking_active ? VerticalBlankingHSyncEdges - blanking_hsync_edges_left : 0),
    };
}

void CRTC::select_register(byte value) {
    selected_register = value & 0x1f;
}

byte CRTC::read_selected_register() const {
    if (selected_register < 18) {
        return registers[selected_register] & register_read_masks[selected_register][crtc_type];
    }
    // ACCC §21.2.2 records 0x7f and 0xff for this undefined UM6845R register.
    return crtc_type == TypeUM684R && selected_register == 31 ? 0x7f : 0;
}

void CRTC::write_timed_register(byte reg, byte value, byte dot) {
    if (dot && (((crtc_type == TypeUM684R || crtc_type == TypeMC6845) && reg <= 13) ||
                (crtc_type == TypeUM6845 && (reg == 1 || reg == 2 || reg == 3 || reg == 6 || reg == 8)))) {
        pending_video_write = {VideoWriteKind::Register, reg, value, dot};
    } else {
        write_register(reg, value);
    }
}

void CRTC::write_screen_mode(byte mode, byte dot) {
    if (dot) {
        pending_video_write = {VideoWriteKind::ScreenMode, 0, mode, dot};
    } else {
        gatearray.requested_scr_mode = mode;
    }
}

void CRTC::apply_video_write() {
    // Keep the pending event visible to the R8 handler until the write is applied.
    if (pending_video_write.kind == VideoWriteKind::Register) {
        write_register(pending_video_write.reg, pending_video_write.value);
    } else if (pending_video_write.kind == VideoWriteKind::ScreenMode) {
        gatearray.requested_scr_mode = pending_video_write.value;
    }
    pending_video_write.kind = VideoWriteKind::None;
}

void CRTC::write_register(byte reg, byte value) {
    if (reg >= 18) {
        return;
    }

    const bool type0 = crtc_type == TypeUM6845;
    const bool type1 = crtc_type == TypeUM684R;
    const bool type2 = crtc_type == TypeMC6845;
    const byte masked_value = value & register_write_masks[reg][crtc_type];

    switch (reg) {
        case 0:
            if (type0 && character_counter == 1) {
                if (registers[0] == 1 && masked_value > 1) {
                    short_line_extended = true;
                } else if (masked_value == 1) {
                    short_line_extended = false;
                    character_row_advance_pending = type0_raster_matches();
                }
            }
            registers[0] = masked_value;
            break;

        case 1:
            if (type1 || type2) {
                registers[1] = masked_value;
                break;
            }
            if (character_counter == registers[1] && character_counter != masked_value) {
                display_end_age = 3;
            }
            registers[1] = masked_value;
            if (character_counter == registers[1]) {
                display_end_age = 0;
            }
            latch_horizontal_display_registers();
            update_vertical_border_and_field_parity();
            break;

        case 3:
            if (type0 && crtc_vsync_active && vsync_width != (masked_value >> 4)) {
                // A new width matching this full scan can terminate VSYNC at HSYNC.
                vsync_end_at_hsync_pending = vsync_clock != VSyncClock::PartialLine && !hsync_ended_in_vsync_line &&
                                             ((vsync_width_counter + 1) & 15) == (masked_value >> 4);
            }
            registers[3] = masked_value;
            hsync_width = masked_value & 0x0f;
            vsync_width = masked_value >> 4;
            break;

        case 4:
            registers[4] = masked_value;
            if (type2) {
                update_type2_last_line_on_write(false);
            }
            break;

        case 6:
            registers[6] = masked_value;
            if (type1) {
                update_type1_vertical_display();
            } else {
                update_vertical_border_and_field_parity();
            }
            break;

        case 7: {
            registers[7] = masked_value;
            if (type1) {
                compare_type1_vsync(true);
                break;
            }
            if (type2) {
                compare_type2_vsync(true);
                break;
            }
            const bool row_matches = character_row_counter == registers[7];
            if (!row_matches) {
                vsync_row_matched = false;
                type0_vsync_start = Type0VSyncStart::None;
            } else if (!vsync_row_matched) {
                vsync_row_matched = true;
                if (character_counter >= 2) {
                    schedule_type0_vsync(true);
                }
            }
            break;
        }

        case 8: {
            if (type1) {
                write_type1_interlace(masked_value);
                break;
            }
            if (type2) {
                registers[8] = masked_value;
                // C5/C9: entering IVM on the first raster of an odd field
                // inserts a copy of that first raster before counting resumes.
                type2_repeat_first_raster |= masked_value == 3 && !interlaced_video_addressing &&
                                             odd_field && character_row_counter == 0 && raster_counter == 0;
                interlaced_video_addressing = masked_value == 3;
                break;
            }
            // Enabling +1 skew at the terminal R1 match adds a delay to the
            // next character. The border already latched at this match survives.
            const bool keep_border = pending_video_write.kind == VideoWriteKind::Register &&
                                     pending_video_write.dot == LateVideoWriteDot && character_counter == registers[0] &&
                                     character_counter == registers[1] &&
                                     (registers[8] & 0x30) == 0 && (masked_value & 0x30) == 0x10 &&
                                     !next_display.horizontal_window;
            registers[8] = masked_value;
            latch_horizontal_display_registers();
            if (keep_border) {
                next_display.horizontal_window = false;
            }
            if (!vertical_counters_frozen) {
                raster_limit_matched = type0_raster_matches();
                raster_reset_pending = raster_limit_matched;
            }
            break;
        }

        case 9: {
            registers[9] = masked_value;
            if (type2) {
                update_type2_last_line_on_write(true);
                break;
            }
            if (type1 || vertical_counters_frozen) {
                break;
            }
            raster_limit_matched = type0_raster_matches();
            raster_reset_pending = raster_limit_matched;
            if (raster_limit_matched && character_counter == registers[0]) {
                character_row_advance_pending = true;
            }
            break;
        }

        case 5:
            if (type1 && registers[5] == 0 && masked_value != 0 && character_counter == registers[0]) {
                type1_pending_rfd = true;
            }
            [[fallthrough]];
        case 2:
        case 10:
        case 11:
        case 14:
        case 15:
            registers[reg] = masked_value;
            break;

        case 16:
        case 17:
            // Light pen registers are read-only on the emulated CRTC.
            break;

        case 12:
        case 13:
            registers[reg] = masked_value;
            programmed_start_address = registers[13] | (static_cast<word>(registers[12]) << 8);
            break;
    }
}

void CRTC::update_states(int t_states) {
    const int character_ticks = t_states >> 2;
    if (crtc_type == TypeUM684R) {
        update_type1_states(character_ticks);
        return;
    }
    if (crtc_type == TypeMC6845) {
        update_type2_states(character_ticks);
        return;
    }
    for (int tick = 0; tick < character_ticks; ++tick) {
        // Output uses the state latched on the previous character.
        draw_character_with_timed_writes();

        // Fetch the address and latch the display state for the next character.
        video_fetch_address = video_address_for_character();
        const bool end_of_scan = character_counter == registers[0];
        split_horizontal_border = end_of_scan && registers[1] > registers[0] && ((registers[8] >> 4) & 3) == 0;
        split_vertical_border = !vertical_border_active && registers[6] == 0 &&
                                character_row_counter == 0 && raster_counter == 0;
        current_display = next_display;

        vdu.advance_beam_by_character();

        // Type 0 samples VMA before C0 advances, including when R1=0 or R1=R0.
        if (character_counter == registers[1] && type0_raster_matches()) {
            next_scan_address_latch = (scan_start_address + character_counter) & 0x3fff;
        }
        // Repeated C0=0 can complete a pending C4 increment without clocking
        // C9 or VSYNC. C0=1 re-enables the vertical counters.
        const bool repeat_line_start = end_of_scan && character_counter == 0;
        const bool new_scan = end_of_scan && !repeat_line_start;
        if (!repeat_line_start && character_counter <= 2) {
            update_type0_last_line();
        }
        if (repeat_line_start) {
            if (!vertical_counters_frozen) {
                freeze_vertical_counters();
            }
        } else if (new_scan) {
            previous_line_end_c0 = character_counter;
            character_counter = 0;
        } else {
            character_counter++;
            if (character_counter == 1 && vertical_counters_frozen) {
                vertical_counters_frozen = false;
                raster_limit_matched = type0_raster_matches();
                raster_reset_pending = raster_limit_matched;
            }
        }

        if (!repeat_line_start && character_counter == registers[0]) {
            character_row_advance_pending = type0_raster_matches();
        }

        if (new_scan) {
            if (vsync_clock != VSyncClock::HalfLine) {
                clock_vsync();
            }
            scan_start_address = next_scan_address_latch;
            finish_type0_vertical_scan();
            advance_type0_vertical_position();
        }

        if (!repeat_line_start && character_counter == registers[0] / 2) {
            if (vsync_clock == VSyncClock::HalfLine) {
                clock_vsync();
            }
            if (type0_vsync_start == Type0VSyncStart::HalfLine) {
                type0_vsync_start = Type0VSyncStart::None;
                start_vsync(VSyncClock::HalfLine);
            }
        }

        if (end_vsync_pending) {
            crtc_vsync_active = false;
            vsync_clock = VSyncClock::LineStart;
            end_vsync_pending = false;
        }
        if (new_scan || repeat_line_start || gate_array_vsync_active) {
            update_monitor_frame_from_gate_array_vsync();
        }

        update_type0_display_for_next_character(end_of_scan);
    }
}

void CRTC::draw_pixels(int start, int end, PixelSource source) {
    if (vdu.framebuffer_y < 0 || vdu.framebuffer_y > VDU::MaxDrawn) {
        return;
    }
    const int x = vdu.beam_x_in_frame();
    start = std::max(start, -x);
    end = std::min(end, VDU::ScreenWidth - x);
    if (start >= end) {
        return;
    }

    rgb_t* pixels = vdu.video + VDU::ScreenWidth * vdu.framebuffer_y + (x + start);
    if (source != PixelSource::Screen) {
        std::fill_n(pixels, end - start, source == PixelSource::Border ? gatearray.border_colour : gatearray.black_colour);
        return;
    }

    const int mode = gatearray.scr_mode;
    const int latch_dot = screen_mode_latch_dot;
    for (int dot = start; dot < end;) {
        const int byte_index = dot / DotsPerVideoByte;
        const int byte_start = byte_index * DotsPerVideoByte;
        const int byte_end = std::min(end, byte_start + DotsPerVideoByte);
        const word address = video_fetch_address + byte_index;
        const byte value = memory.banks[address >> 14][address & Memory::BankAddressMask].data;
        const auto& pens = gatearray.pixel_mode[mode][value];
        const int normal_end = latch_dot >= byte_start ? std::min(latch_dot, byte_end) : byte_end;
        for (; dot < normal_end; ++dot) {
            *pixels++ = gatearray.working_colours[pens[dot - byte_start]];
        }

        if (dot < byte_end) {
            // The shifter retains the rotations made in this byte before the mode changed.
            constexpr int pixel_width[] = {4, 2, 1, 4};
            const int before = latch_dot - byte_start - 1;
            const int shifts_before_latch = before / pixel_width[screen_mode_before_latch] - before / pixel_width[mode];
            for (; dot < byte_end; ++dot) {
                const int shifts = shifts_before_latch + (dot - byte_start) / pixel_width[mode];
                const byte pen = gatearray.pixel_mode[mode][static_cast<byte>(value << shifts)][0];
                *pixels++ = gatearray.working_colours[pen];
            }
        }
    }
}

void CRTC::draw_whole_character() {
    const PixelSource source = (crtc_hsync_active || blanking_hsync_edges_left != 0)
                                   ? PixelSource::Black
                                   : (current_display.displays_pixels() ? PixelSource::Screen : PixelSource::Border);
    if (source == PixelSource::Screen && screen_mode_latch_dot == DotsPerCharacter) {
        const int x = vdu.beam_x_in_frame();
        const int y = vdu.framebuffer_y;
        if (x >= 0 && x <= VDU::ScreenWidth - DotsPerCharacter && y >= 0 && y <= VDU::MaxDrawn) {
            // A fully visible character without a mode change expands two complete video bytes.
            rgb_t* pixels = vdu.video + VDU::ScreenWidth * y + x;
            const auto& pixel_mode = gatearray.pixel_mode[gatearray.scr_mode];
            for (int byte_index = 0; byte_index < DotsPerCharacter / DotsPerVideoByte; ++byte_index) {
                const word address = video_fetch_address + byte_index;
                const byte value = memory.banks[address >> 14][address & Memory::BankAddressMask].data;
                const auto& pens = pixel_mode[value];
                for (int dot = 0; dot < DotsPerVideoByte; ++dot) {
                    *pixels++ = gatearray.working_colours[pens[dot]];
                }
            }
            return;
        }
    }
    draw_pixels(0, DotsPerCharacter, source);
}

void CRTC::draw_display_span(int start, int end) {
    if (crtc_hsync_active || blanking_hsync_edges_left != 0) {
        draw_pixels(start, end, PixelSource::Black);
        return;
    }
    const int blank_end = std::min<int>(end, vertical_blanking_end_dot);
    if (start < blank_end) {
        draw_pixels(start, blank_end, PixelSource::Black);
        start = blank_end;
    }
    const bool display = current_display.displays_pixels();
    if (display && (split_horizontal_border || split_vertical_border)) {
        draw_pixels(start, std::min(end, DotsPerVideoByte), PixelSource::Screen);
        draw_pixels(std::max(start, DotsPerVideoByte), end, PixelSource::Border);
    } else {
        draw_pixels(start, end, display ? PixelSource::Screen : PixelSource::Border);
    }
}

void CRTC::start_dot_timed_hsync(bool keep_counter) {
    crtc_hsync_active = true;
    hsync_age_in_characters = 0;
    if (!keep_counter) {
        hsync_width_counter = 0;
    }
}

void CRTC::end_monitor_hsync(int dot) {
    if (monitor_hsync_active) {
        monitor_hsync_active = false;
        // A roughly two-dot C-HSYNC (R3l=2) does not lock the CRT.
        if (vdu.hsync_age_in_subpixels(dot) > 3 * VDU::SubpixelsPerDot) {
            vdu.end_hsync(dot);
        }
    }
}

void CRTC::latch_screen_mode_at_dot(int dot) {
    screen_mode_before_latch = gatearray.scr_mode;
    screen_mode_latch_dot = dot;
    gatearray.scr_mode = gatearray.requested_scr_mode;
}

void CRTC::end_dot_timed_hsync(int dot) {
    // The monitor's vertical component spans falling HSYNC edges 2 to 6.
    constexpr int monitor_vsync_start_edge = 2;
    constexpr int monitor_vsync_end_edge = 6;

    // On Types 0 and 1 the normal falling HSYNC at C0=0 precedes the VSYNC
    // rising edge on that character (ACCC §16.2.2, R2=50 and R3l=14).
    const bool normal_hsync_end = (crtc_type == TypeUM6845 && dot == EarlyVideoWriteDot) ||
                                  (crtc_type == TypeUM684R && dot == EarlyVideoWriteDot + 1);
    const bool before_vsync = normal_hsync_end && character_counter == 0 && !vertical_counters_frozen &&
                              crtc_vsync_active && vsync_clock == VSyncClock::LineStart &&
                              vsync_width_counter == 0 && blanking_hsync_edges_left == VerticalBlankingHSyncEdges;
    crtc_hsync_active = false;
    hsync_ended_in_vsync_line = true;
    if (vsync_end_at_hsync_pending) {
        crtc_vsync_active = false;
        vsync_clock = VSyncClock::LineStart;
        vsync_end_at_hsync_pending = false;
    }
    end_monitor_hsync(dot);
    clock_gate_array_interrupts(!before_vsync);
    if (!before_vsync && blanking_hsync_edges_left && --blanking_hsync_edges_left == 0) {
        vertical_blanking_end_dot = dot + 1;
    }
    gate_array_vsync_active = blanking_hsync_edges_left <= VerticalBlankingHSyncEdges - monitor_vsync_start_edge &&
                             blanking_hsync_edges_left > VerticalBlankingHSyncEdges - monitor_vsync_end_edge;
}

void CRTC::clock_gate_array_interrupts(bool count_vsync_edge) {
    if (++gatearray.sl_count == 52) {
        z80.interrupt_pending = 1;
        gatearray.sl_count = 0;
    }
    if (count_vsync_edge && gatearray.hs_count && --gatearray.hs_count == 0) {
        if (gatearray.sl_count >= 32) {
            z80.interrupt_pending = 1;
        }
        gatearray.sl_count = 0;
    }
}

template<CRTC::Type Timings>
void CRTC::draw_character_with_timed_writes() {
    constexpr bool Type1 = Timings == TypeUM684R;
    constexpr bool Type2 = Timings == TypeMC6845;
    constexpr int monitor_sync_dot = 2;
    constexpr int start_sync_dot = EarlyVideoWriteDot + Type1 - Type2;
    constexpr int end_sync_dot = EarlyVideoWriteDot + Type1;
    constexpr int late_write_dot = LateVideoWriteDot - Type2;
    constexpr int mode_dot = end_sync_dot + 1;

    vertical_blanking_end_dot = 0;
    screen_mode_latch_dot = DotsPerCharacter;
    const bool sync_at_start = crtc_hsync_active;
    const int sync_age = hsync_age_in_characters;

    // On the 40010, C-HSYNC starts just ahead of the normal two-character
    // deadline and caps at four characters, regardless of the dot of R2.JIT.
    if (sync_at_start && sync_age == 2) {
        monitor_hsync_active = true;
        vdu.begin_hsync(monitor_sync_dot);
    } else if (sync_at_start && sync_age == 6) {
        end_monitor_hsync(monitor_sync_dot);
    }

    if constexpr (Type1 || Type2) {
        if (sync_at_start && (!Type1 || hsync_width != 0) && hsync_width_counter != hsync_width &&
            pending_video_write.kind == VideoWriteKind::None) {
            // The whole character is blank between sync edges. The Gate Array
            // still samples the requested mode at the end of its monitor pulse.
            if (sync_age == 6) {
                gatearray.scr_mode = gatearray.requested_scr_mode;
            }
            draw_pixels(0, DotsPerCharacter, PixelSource::Black);
            hsync_width_counter = (hsync_width_counter + 1) & 15;
            hsync_age_in_characters = std::min(sync_age + 1, 7);
            return;
        }
    }

    const int sync_dot = sync_at_start ? end_sync_dot : start_sync_dot;
    constexpr bool allow_zero_width = Type2;
    draw_display_span(0, std::min<int>(EarlyVideoWriteDot, sync_dot));
    if (pending_video_write.kind != VideoWriteKind::None && pending_video_write.dot == EarlyVideoWriteDot) {
        apply_video_write();
    }
    if constexpr (Type1) {
        draw_display_span(EarlyVideoWriteDot, sync_dot);
    }
    const word width_before_late_write = hsync_width;
    const bool end_at_normal_dot = sync_at_start && (hsync_width_counter == hsync_width || (Type1 && hsync_width == 0)) &&
                                   (!Type2 || character_counter != registers[2]);
    if (end_at_normal_dot) {
        if constexpr (Type2) {
            end_type2_hsync();
        }
        end_dot_timed_hsync(sync_dot);
    }
    if ((!sync_at_start || (Type1 && end_at_normal_dot)) &&
        character_counter == registers[2] && (allow_zero_width || hsync_width != 0)) {
        start_dot_timed_hsync(false);
    }

    const bool sample_mode = sync_at_start && (sync_age == 6 || (end_at_normal_dot && sync_age >= 2 && sync_age < 6));
    if (sample_mode && gatearray.scr_mode != gatearray.requested_scr_mode) {
        draw_display_span(sync_dot, mode_dot);
        latch_screen_mode_at_dot(mode_dot);
        draw_display_span(mode_dot, late_write_dot);
    } else {
        draw_display_span(sync_dot, late_write_dot);
    }

    int last_span_start = late_write_dot;
    if (pending_video_write.kind != VideoWriteKind::None) {
        const auto kind = pending_video_write.kind;
        const byte reg = pending_video_write.reg;
        apply_video_write();
        if (kind == VideoWriteKind::Register && reg == 2) {
            if ((!sync_at_start || (Type1 && end_at_normal_dot)) &&
                !crtc_hsync_active && character_counter == registers[2] && (allow_zero_width || hsync_width != 0)) {
                start_dot_timed_hsync(false);
            }
        } else if (kind == VideoWriteKind::Register && reg == 3 && hsync_width != width_before_late_write) {
            if (crtc_hsync_active && (hsync_width_counter == hsync_width || (Type1 && hsync_width == 0)) &&
                (!Type2 || sync_at_start || hsync_width != 0)) {
                const int end_dot = LateVideoWriteDot + (Type1 && sync_at_start);
                if constexpr (Type1 || Type2) {
                    draw_display_span(last_span_start, end_dot);
                    last_span_start = end_dot;
                }
                if constexpr (Type2) {
                    end_type2_hsync();
                }
                end_dot_timed_hsync(end_dot);
                if (sync_age >= 2 && sync_age < 6 && gatearray.scr_mode != gatearray.requested_scr_mode) {
                    draw_display_span(end_dot, end_dot + 1);
                    latch_screen_mode_at_dot(end_dot + 1);
                    last_span_start = end_dot + 1;
                }
            } else if (!Type1 && !Type2 && end_at_normal_dot && character_counter == registers[2]) {
                start_dot_timed_hsync(true);
            }
        }
    }
    draw_display_span(last_span_start, DotsPerCharacter);

    if (crtc_hsync_active) {
        hsync_width_counter = (hsync_width_counter + 1) & 15;
        hsync_age_in_characters = std::min(hsync_age_in_characters + 1, 7);
    }
    if constexpr (Type2) {
        // These dots delimit spans inside this character only.
        screen_mode_latch_dot = DotsPerCharacter;
        vertical_blanking_end_dot = 0;
    }
}

void CRTC::update_type1_states(int character_ticks) {
    next_display.horizontal_output_enabled = true;
    for (int tick = 0; tick < character_ticks; ++tick) {
        bool last_raster_before_write = false;
        bool shorten_at_line_start = false;
        bool defer_vsync_write = false;
        if (pending_video_write.kind == VideoWriteKind::Register) {
            const bool terminal = character_counter == registers[0];
            if (pending_video_write.dot == LateVideoWriteDot) {
                last_raster_before_write = terminal && character_row_counter == registers[4] && type1_raster_matches();
                // B6: R0=0 catches the first line-start comparison even
                // when the register OUT arrives in the first post-wrap slot.
                shorten_at_line_start = pending_video_write.reg == 0 && pending_video_write.value == 0 &&
                                        character_counter == 1;
            } else if (terminal && pending_video_write.reg == 7) {
                // B6: a block OUT on the final character misses the old C4.
                defer_vsync_write = true;
                pending_video_write.kind = VideoWriteKind::None;
            }
        }

        if (crtc_hsync_active || (character_counter == registers[2] && hsync_width != 0) ||
            pending_video_write.kind != VideoWriteKind::None) {
            draw_character_with_timed_writes<TypeUM684R>();
        } else {
            screen_mode_latch_dot = DotsPerCharacter;
            draw_whole_character();
        }

        if (character_counter == 0 && (character_row_counter == 0 || type1_reload_start_address)) {
            scan_start_address = programmed_start_address;
        }
        if (character_counter == registers[1]) {
            next_display.horizontal_window = false;
            // On 1A, RFD lets field parity participate in VMA' sampling even
            // when IVM is off. C9/C4 still use their ordinary comparison.
            const bool address_match = type1_rfd && !interlaced_video_addressing
                ? ((raster_counter & ~1) | odd_field) == registers[9]
                : type1_raster_matches();
            if (address_match) {
                next_scan_address_latch = (scan_start_address + character_counter) & 0x3fff;
                type1_reload_start_address = false;
            }
        }
        video_fetch_address = video_address_for_character();
        current_display = next_display;
        vdu.advance_beam_by_character();

        if (character_counter == registers[0] || shorten_at_line_start) {
            character_counter = 0;
            next_display.horizontal_window = true;
            finish_type1_scan(last_raster_before_write);
            if (defer_vsync_write) {
                write_register(7, pending_video_write.value);
            }
        } else {
            // OUT (C),r can extend a line after its terminal vertical
            // comparison. Preserve it until the eventual end of this scan.
            type1_pending_rfd |= last_raster_before_write && pending_video_write.reg == 0 && registers[5] == 0;
            ++character_counter;
        }

        if ((vsync_at_half_line || vsync_clock == VSyncClock::HalfLine) &&
            character_counter == registers[0] / 2) {
            if (vsync_clock == VSyncClock::HalfLine) {
                clock_vsync();
            }
            if (vsync_at_half_line && (!crtc_vsync_active || end_vsync_pending)) {
                vsync_at_half_line = false;
                if (end_vsync_pending) {
                    crtc_vsync_active = false;
                }
                start_vsync(VSyncClock::HalfLine);
            }
        }
        if (end_vsync_pending) {
            crtc_vsync_active = false;
            vsync_clock = VSyncClock::LineStart;
            end_vsync_pending = false;
        }
        if (character_counter == 0 || gate_array_vsync_active) {
            update_monitor_frame_from_gate_array_vsync();
        }
    }
}

bool CRTC::type1_raster_matches() const {
    // For even R9, alternate rows finish on R9 and R9-1 (§19.5.3).
    const int mismatch = interlaced_video_addressing && ((raster_counter ^ registers[9]) & 1);
    return raster_counter == ((registers[9] - mismatch) & 31);
}

void CRTC::finish_type1_scan(bool adjustment_requested) {
    if (vsync_clock != VSyncClock::HalfLine) {
        clock_vsync();
    }

    const bool row_ends = type1_raster_matches();
    const bool last_row = character_row_counter == registers[4];
    const byte adjustment = registers[5];
    const bool needs_interlace_line = (registers[8] & 1) && !odd_field;
    bool restart = false;

    if (interlace_extra_line_active) {
        interlace_extra_line_active = false;
        restart = true;
    } else if (vertical_adjustment_active) {
        const bool adjustment_ends = clock_vertical_adjustment();
        if (adjustment != 0 && adjustment_ends) {
            vertical_adjustment_active = false;
            interlace_extra_line_active = needs_interlace_line;
            restart = !needs_interlace_line;
        } else {
            // R5=0 leaves the adjustment armed and C5 circulating, but
            // restores the ordinary C4=R4 frame comparison.
            restart = adjustment == 0 && row_ends && last_row;
        }
    } else if ((row_ends && last_row) || adjustment_requested) {
        vertical_adjustment_active = adjustment != 0;
        vertical_adjustment_counter = 0;
        interlace_extra_line_active = !vertical_adjustment_active && needs_interlace_line;
        restart = !vertical_adjustment_active && !interlace_extra_line_active && row_ends && last_row;
    }

    if (restart) {
        const bool border_compared = character_row_counter == 0 && registers[6] == 0;
        character_row_counter = 0;
        odd_field = !odd_field;
        odd_raster_address = odd_field;
        raster_counter = interlaced_video_addressing && odd_raster_address;
        vertical_border_active = registers[6] == 0 && !border_compared;
        type1_rfd = false;
        type1_reload_start_address = false;
    } else if (row_ends) {
        character_row_counter = (character_row_counter + 1) & 127;
        if (!type1_rfd) {
            type1_reload_start_address = false;
        }
        if ((registers[9] & 1) == 0) {
            odd_raster_address = !odd_raster_address;
        }
        raster_counter = interlaced_video_addressing && odd_raster_address;
        scan_start_address = next_scan_address_latch;
        if (character_row_counter == 0) {
            vertical_border_active = false;
        }
    } else {
        raster_counter = (raster_counter + (interlaced_video_addressing ? 2 : 1)) & 31;
    }
    if (type1_pending_rfd) {
        type1_rfd = true;
        type1_reload_start_address = true;
        type1_pending_rfd = false;
    }
    if (last_row && registers[4] == 0 && character_row_counter == 1 && vertical_adjustment_active) {
        type1_reload_start_address = true;
    }
    if (character_row_counter == 0 || type1_reload_start_address) {
        scan_start_address = programmed_start_address;
    }
    video_raster_offset = (raster_counter & 7) << 11;

    if (registers[6] != 0 && character_row_counter == registers[6]) {
        vertical_border_active = true;
    }
    next_display.vertical_display = !vertical_border_active && registers[6] != 0;
    type1_status_border = vertical_border_active;
    compare_type1_vsync(false);
}

void CRTC::update_type1_vertical_display() {
    vertical_border_active |= character_row_counter == registers[6];
    next_display.vertical_display = !vertical_border_active && registers[6] != 0;
}

void CRTC::compare_type1_vsync(bool from_register_write) {
    const bool match = character_row_counter == registers[7];
    if (!match) {
        vsync_at_half_line = false;
    } else if (!vsync_row_matched && (!crtc_vsync_active || end_vsync_pending)) {
        if (!from_register_write && (registers[8] & 1) && !odd_field) {
            vsync_at_half_line = true;
        } else {
            if (end_vsync_pending) {
                crtc_vsync_active = false;
            }
            start_vsync();
        }
    }
    vsync_row_matched = match;
}

void CRTC::write_type1_interlace(byte value) {
    registers[8] = value;
    const bool ivm = value == 3;
    if (ivm == interlaced_video_addressing) {
        return;
    }
    const bool alternate = (character_row_counter & 1) && !(registers[9] & 1);
    odd_raster_address = (raster_counter & 1) != alternate;
    if (ivm) {
        if (!odd_field) {
            odd_raster_address = alternate;
        }
        odd_field = odd_field && (odd_raster_address != alternate);
        raster_counter = (raster_counter & ~1) | odd_raster_address;
        video_raster_offset = (raster_counter & 7) << 11;
    } else {
        odd_field = odd_raster_address;
    }
    interlaced_video_addressing = ivm;
}

bool CRTC::clock_vertical_adjustment() {
    vertical_adjustment_counter = (vertical_adjustment_counter + 1) & 31;
    return vertical_adjustment_counter == registers[5];
}

void CRTC::update_type2_states(int character_ticks) {
    next_display.horizontal_output_enabled = true;
    for (int tick = 0; tick < character_ticks; ++tick) {
        const bool line_start = character_counter == 0;
        const word r9_before_write = registers[9];
        const bool sync_inhibits_line_start = line_start && (character_counter == registers[2] ||
            (crtc_hsync_active && hsync_width_counter != hsync_width));

        // The R1 comparator sees the old width even if a write lands on the
        // matching character. At C0=0 it also sees the preceding last-line latch.
        if (character_counter == registers[1]) {
            sample_type2_video_address();
            next_display.horizontal_window = false;
            // Reaching R1 during the first-raster R6 conflict makes the
            // vertical border persist for the rest of this frame.
            if (registers[6] == 0 && character_row_counter == 0 && raster_counter == 0) {
                vertical_border_active = true;
                next_display.vertical_display = false;
            }
        }
        if (line_start) {
            if (type2_reload_scan_address) {
                scan_start_address = next_scan_address_latch;
                type2_reload_scan_address = false;
            }
            type2_last_line_management = !type2_previous_last_line && (character_row_counter != 0 || raster_counter != 0);
            next_display.horizontal_window = registers[1] != 0 && !sync_inhibits_line_start;
        }

        if (crtc_hsync_active || character_counter == registers[2] || pending_video_write.kind != VideoWriteKind::None) {
            draw_character_with_timed_writes<TypeMC6845>();
        } else if (split_horizontal_border || split_vertical_border) {
            draw_display_span(0, DotsPerCharacter);
        } else {
            draw_whole_character();
        }

        if (line_start) {
            // At C0=0 the R4 write is visible, while R9 is still sampled
            // from before the write. A pulse covering this slot inhibits it.
            type2_last_row_at_scan_start = character_row_counter == registers[4];
            type2_last_line = !sync_inhibits_line_start && !type2_previous_last_line &&
                              type2_last_row_at_scan_start && raster_counter == r9_before_write;
        }

        const word ra = interlaced_video_addressing ? (type2_interlace_raster * 2 + odd_field) : raster_counter;
        video_raster_offset = (ra & 7) << 11;
        video_fetch_address = video_address_for_character();
        const bool end_of_scan = character_counter == registers[0];
        split_horizontal_border = end_of_scan && registers[1] > registers[0];
        split_vertical_border = !vertical_border_active && registers[6] == 0 &&
                                character_row_counter == 0 && raster_counter == 0;
        current_display = next_display;
        vdu.advance_beam_by_character();

        if (end_of_scan) {
            character_counter = 0;
            finish_type2_scan();
        } else {
            ++character_counter;
        }
        if ((vsync_at_half_line || vsync_clock == VSyncClock::HalfLine) && character_counter == registers[0] / 2) {
            if (vsync_clock == VSyncClock::HalfLine) {
                clock_vsync();
            }
            if (vsync_at_half_line) {
                vsync_at_half_line = false;
                const bool inhibited = crtc_hsync_active ||
                                       (character_counter != 0 && character_counter == registers[2]);
                start_type2_vsync(VSyncClock::HalfLine, inhibited);
            }
        }
        if (end_vsync_pending) {
            crtc_vsync_active = false;
            type2_ghost_vsync = false;
            vsync_clock = VSyncClock::LineStart;
            end_vsync_pending = false;
        }
        if (end_of_scan || gate_array_vsync_active) {
            update_monitor_frame_from_gate_array_vsync();
        }
        type2_hsync_ended_this_character = false;
    }
}

void CRTC::sample_type2_video_address() {
    if (type2_last_line || (vertical_adjustment_active && ((vertical_adjustment_counter + 1) & 31) == registers[5])) {
        if (character_counter == 0) {
            // R1=0 grants only the AND half of the R12/R13 transfer.
            next_scan_address_latch &= programmed_start_address;
        } else {
            next_scan_address_latch = programmed_start_address;
        }
    } else if (interlaced_video_addressing
                   ? (registers[9] & 1) && type2_interlace_raster == registers[9] / 2
                   : raster_counter == registers[9]) {
        next_scan_address_latch = (scan_start_address + character_counter) & 0x3fff;
    }
}

void CRTC::update_type2_last_line_on_write(bool raster_changed) {
    const bool outside_hsync = !crtc_hsync_active && character_counter != registers[2];
    // C7 distinguishes a lone R9 write on a row which already matched R4 at
    // C0=0 from a pair of R4/R9 writes that establishes both matches mid-line.
    if (character_counter != 0 && type2_last_line_management &&
        (outside_hsync || (raster_changed && type2_last_row_at_scan_start))) {
        type2_last_line |= character_row_counter == registers[4] && raster_counter == registers[9];
    }
}

void CRTC::end_type2_hsync() {
    type2_hsync_ended_this_character = true;
    type2_previous_last_line = character_row_counter == registers[4] && raster_counter == registers[9];
    if (!type2_previous_last_line) {
        type2_last_line_management = true;
    }
}

void CRTC::finish_type2_scan() {
    if (vsync_clock != VSyncClock::HalfLine) {
        clock_vsync();
    }
    if (type2_repeat_first_raster) {
        type2_repeat_first_raster = false;
        type2_interlace_raster = 0;
        type2_reload_scan_address = true;
        return;
    }
    const bool row_ends = raster_counter == registers[9];
    const bool half_row_ends = raster_counter == registers[9] / 2;
    const bool needs_interlace_line = (registers[8] & 1) && next_field_odd;
    bool restart = false;

    if (interlace_extra_line_active) {
        interlace_extra_line_active = false;
        restart = true;
    } else if (vertical_adjustment_active) {
        if (clock_vertical_adjustment()) {
            vertical_adjustment_active = false;
            interlace_extra_line_active = needs_interlace_line;
            restart = !needs_interlace_line;
        }
    } else if (type2_last_line) {
        vertical_adjustment_counter = 0;
        vertical_adjustment_active = registers[5] != 0;
        interlace_extra_line_active = !vertical_adjustment_active && needs_interlace_line;
        restart = !vertical_adjustment_active && !interlace_extra_line_active;
    }

    if (restart) {
        raster_counter = 0;
        character_row_counter = 0;
        odd_field = next_field_odd;
        vertical_border_active = false;
    } else if (row_ends) {
        raster_counter = 0;
        character_row_counter = (character_row_counter + 1) & 127;
        if (character_row_counter == 0) {
            odd_field = next_field_odd;
            vertical_border_active = false;
        }
    } else {
        raster_counter = (raster_counter + 1) & 31;
    }
    type2_interlace_raster = restart || row_ends || half_row_ends ? 0 : (type2_interlace_raster + 1) & 31;
    type2_reload_scan_address = restart || row_ends ||
        (interlaced_video_addressing && half_row_ends && (registers[9] & 1));
    update_vertical_border_and_field_parity();
    compare_type2_vsync(false);
}

void CRTC::compare_type2_vsync(bool from_register_write) {
    const bool match = character_row_counter == registers[7];
    if (!match) {
        vsync_at_half_line = false;
    } else if (!vsync_row_matched && ((!crtc_vsync_active && !type2_ghost_vsync) || end_vsync_pending)) {
        if (!from_register_write && (registers[8] & 1) && !odd_field) {
            vsync_at_half_line = true;
        } else {
            const bool inhibited = crtc_hsync_active ||
                (from_register_write && (character_counter == registers[2] || type2_hsync_ended_this_character));
            start_type2_vsync(VSyncClock::LineStart, inhibited);
        }
    }
    vsync_row_matched = match;
}

void CRTC::start_type2_vsync(VSyncClock clock, bool inhibited) {
    if ((crtc_vsync_active || type2_ghost_vsync) && !end_vsync_pending) {
        return;
    }
    crtc_vsync_active = false;
    type2_ghost_vsync = inhibited;
    if (inhibited) {
        vsync_width_counter = 0;
        vsync_clock = clock;
        end_vsync_pending = false;
    } else {
        start_vsync(clock);
    }
}

inline void CRTC::update_type0_display_for_next_character(bool end_of_scan) {
    // The start comparator also fires while C0 repeats at R0=0.
    display_start_age = end_of_scan ? 0 : std::min(display_start_age + 1, 3);
    if (character_counter == registers[1]) {
        display_end_age = 0;
    } else if (end_of_scan && registers[1] > registers[0]) {
        display_end_age = 1;
    } else {
        display_end_age = std::min(display_end_age + 1, 3);
    }
    update_horizontal_display_with_skew();
    update_vertical_border_and_field_parity();
}

void CRTC::update_horizontal_display_with_skew() {
    const int display_skew = (registers[8] >> 4) & 3;
    const bool force_border = display_skew == 3;
    // R8=0x30 masks DISPEN. The R0/R1 display window still runs without a delay.
    const int delay = force_border ? 0 : display_skew;
    bool display = current_display.horizontal_window;
    if (display_start_age == delay) {
        display = true;
    }
    if (display_end_age == delay) {
        display = false;
    }
    next_display.horizontal_output_enabled = !force_border;
    next_display.horizontal_window = display;
}

void CRTC::update_vertical_border_and_field_parity() {
    if (character_row_counter == registers[6]) {
        next_field_odd = !odd_field;
        if (character_row_counter != 0 || raster_counter != 0 || character_counter == registers[1]) {
            vertical_border_active = true;
        }
    }
    next_display.vertical_display = !vertical_border_active;
}

void CRTC::update_monitor_frame_from_gate_array_vsync() {
    if (vdu.lines_since_frame_start >= vdu.frame_timeout_threshold ||
        (gate_array_vsync_active && vdu.lines_since_frame_start > vdu.vsync_acceptance_threshold)) {
        vdu.complete_frame(gatearray.black_colour);
    }
}

void CRTC::start_vsync(VSyncClock clock) {
    end_vsync_pending = false;
    if (!crtc_vsync_active) {
        vsync_width_counter = 0;
        vsync_clock = clock;
        crtc_vsync_active = true;
        blanking_hsync_edges_left = VerticalBlankingHSyncEdges;
        gatearray.hs_count = 2;
        gate_array_vsync_active = false;
        hsync_ended_in_vsync_line = false;
        vsync_end_at_hsync_pending = false;
    }
}

void CRTC::clock_vsync() {
    hsync_ended_in_vsync_line = false;
    vsync_end_at_hsync_pending = false;
    if (vsync_clock == VSyncClock::PartialLine) {
        // An R7-triggered pulse counts full lines from the next C0=0.
        vsync_clock = VSyncClock::LineStart;
    } else if (crtc_vsync_active || type2_ghost_vsync) {
        vsync_width_counter = (vsync_width_counter + 1) & 15;
        if (vsync_width_counter == vsync_width) {
            vsync_width_counter = 0;
            end_vsync_pending = true;
        }
    }
}

void CRTC::schedule_type0_vsync(bool from_register_write) {
    if (crtc_vsync_active && !end_vsync_pending) {
        return;
    }
    if ((registers[8] & 1) != 0 && !odd_field) {
        if (character_counter == registers[0] / 2) {
            start_vsync(VSyncClock::HalfLine);
        } else {
            type0_vsync_start = Type0VSyncStart::HalfLine;
        }
    } else if ((registers[8] & 3) == 3 && odd_field && (registers[9] & 1) != 0 &&
               (character_row_counter & 1) != 0 && raster_counter == 0) {
        type0_vsync_start = Type0VSyncStart::NextRaster;
    } else {
        start_vsync(from_register_write ? VSyncClock::PartialLine : VSyncClock::LineStart);
    }
}

word CRTC::type0_raster_address() const {
    return interlaced_video_addressing ? ((raster_counter << 1) | odd_raster_address) & 31 : raster_counter;
}

bool CRTC::type0_raster_matches() const {
    word limit = registers[9];
    if ((registers[8] & 3) == 3) {
        const bool odd = interlaced_video_addressing ? odd_raster_address : odd_field;
        // With an odd R9 a character has one more even raster than odd raster.
        limit += (limit & 1) != odd;
    }
    return type0_raster_address() == (limit & 31);
}

void CRTC::advance_type0_vertical_position() {
    if (frame_restart_pending && !interlace_extra_line_active && (registers[8] & 1) && next_field_odd) {
        interlace_extra_line_active = true;
        frame_restart_pending = false;
        if (!vertical_adjustment_active) {
            character_row_advance_pending = true;
            raster_reset_pending = true;
        }
    }

    const bool character_start = frame_restart_pending || character_row_advance_pending;
    const bool raster_wrap = !raster_reset_pending && raster_counter == 31;
    if (frame_restart_pending) {
        vertical_adjustment_active = false;
        interlace_extra_line_active = false;
        raster_counter = 0;
        character_row_counter = 0;
    } else {
        raster_counter = raster_reset_pending ? 0 : (raster_counter + 1) & 31;
        if (character_row_advance_pending) {
            character_row_counter = (character_row_counter + 1) & 127;
        }
    }
    frame_restart_pending = false;
    character_row_advance_pending = false;

    if (character_start && character_row_counter == 0 && raster_counter == 0) {
        odd_field = next_field_odd;
        scan_start_address = programmed_start_address;
        next_scan_address_latch = programmed_start_address;
        vertical_border_active = false;
    }
    if (character_start) {
        odd_raster_address = odd_field ^ ((registers[9] & 1) && (character_row_counter & 1));
    }
    // R8 changes the address multiplexer at the scan boundary. The R9
    // comparator can already have seen the newly programmed mode this scan.
    interlaced_video_addressing = (registers[8] & 3) == 3;
    video_raster_offset = (type0_raster_address() & 7) << 11;
    raster_limit_matched = type0_raster_matches();
    raster_reset_pending = raster_limit_matched;

    if (character_row_counter != registers[7]) {
        vsync_row_matched = false;
        type0_vsync_start = Type0VSyncStart::None;
    } else if (type0_vsync_start == Type0VSyncStart::NextRaster) {
        type0_vsync_start = Type0VSyncStart::None;
        start_vsync();
    } else if (!vsync_row_matched && (character_start || raster_wrap)) {
        vsync_row_matched = true;
        if (previous_line_end_c0 >= 2) {
            schedule_type0_vsync(false);
        }
    }
}

void CRTC::update_type0_last_line() {
    // R4 and R9 are sampled before leaving C0=0 and C0=1. R5 is
    // sampled separately at C0=2, including writes during that character.
    switch (character_counter) {
        case 0:
            type0_last_line = !vertical_adjustment_active && character_row_counter == registers[4] && type0_raster_matches()
                                  ? Type0LastLine::MatchedAtC0
                                  : Type0LastLine::None;
            break;

        case 1:
            if (!vertical_adjustment_active && character_row_counter == registers[4] && type0_raster_matches()) {
                type0_last_line = Type0LastLine::Confirmed;
            } else if (type0_last_line == Type0LastLine::MatchedAtC0) {
                type0_last_line = Type0LastLine::ForcedAdjustment;
            } else {
                type0_last_line = Type0LastLine::None;
            }
            if (short_line_extended) {
                // The old R0=1 comparison can advance C4 while the new R0
                // keeps C0 counting, so C9 is left on the current raster.
                if (!character_row_advanced_early && !vertical_adjustment_active && type0_raster_matches()) {
                    vertical_adjustment_active = type0_last_line != Type0LastLine::None;
                    advance_type0_c4_at_line_start();
                    type0_last_line = Type0LastLine::None;
                }
                short_line_extended = false;
            }
            break;

        case 2:
            latched_vertical_adjustment = registers[5];
            if (type0_last_line == Type0LastLine::ForcedAdjustment ||
                (type0_last_line == Type0LastLine::Confirmed && latched_vertical_adjustment != 0)) {
                vertical_adjustment_active = true;
            } else if (type0_last_line == Type0LastLine::Confirmed) {
                frame_restart_pending = true;
            }
            type0_last_line = Type0LastLine::None;
            break;
    }
}

void CRTC::finish_type0_vertical_scan() {
    if (interlace_extra_line_active) {
        frame_restart_pending = true;
        return;
    }
    // A two-character line never reaches the C0=2 test that can disarm
    // vertical adjustment. Even R5=0 can then produce an additional line.
    if (previous_line_end_c0 == 1 && type0_last_line != Type0LastLine::None) {
        vertical_adjustment_active = true;
    }
    type0_last_line = Type0LastLine::None;

    if (character_row_advanced_early) {
        character_row_advance_pending = false;
        character_row_advanced_early = false;
    }
    if (!vertical_adjustment_active) {
        return;
    }

    if (character_row_counter == registers[4]) {
        // The last character can still use R9 to enter the additional rows.
        // A C4 increment may already be latched when a late R9 write changes C9.
        if (raster_reset_pending || !character_row_advance_pending) {
            return;
        }
    } else {
        raster_reset_pending = false;
        character_row_advance_pending = false;
    }

    const int next_raster = (raster_counter + 1) & 31;
    // A late R5 write can schedule the end of adjustment, but cannot
    // cancel an end already armed at C0=2.
    const bool last_line_already_armed = previous_line_end_c0 >= 2 && next_raster == latched_vertical_adjustment;
    const bool short_line_with_zero_adjustment = previous_line_end_c0 == 1 && registers[5] == 0 && raster_counter == 0;
    if (last_line_already_armed || next_raster == registers[5] || short_line_with_zero_adjustment) {
        frame_restart_pending = true;
    }
}

void CRTC::advance_type0_c4_at_line_start() {
    character_row_counter = (character_row_counter + 1) & 127;
    character_row_advanced_early = true;
    vsync_row_matched = character_row_counter == registers[7];
    update_vertical_border_and_field_parity();
}

void CRTC::freeze_vertical_counters() {
    vertical_counters_frozen = true;
    short_line_extended = false;
    type0_last_line = Type0LastLine::None;
    character_row_advance_pending = false;
    frame_restart_pending = false;

    if (!character_row_advanced_early && !vertical_adjustment_active && type0_raster_matches()) {
        vertical_adjustment_active = character_row_counter == registers[4];
        advance_type0_c4_at_line_start();
    }
}

void CRTC::latch_horizontal_display_registers() {
    if (crtc_type == TypeUM6845) {
        update_horizontal_display_with_skew();
        return;
    }

    // Types 1 and 2 mask the display-skew bits of R8.
    next_display.horizontal_output_enabled = true;
}
