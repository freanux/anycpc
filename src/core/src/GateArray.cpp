#include "GateArray.hpp"

#include <cstring>

GateArray::GateArray(Memory& memory) : memory(memory), cpc_brand(BrandAmstrad << 1) {
    for (int i = 0; i < 256; i++) {
        // mode 0
        pixel_mode[0][i][0] = (((i & 128) / 128) | ((i & 8) / 4) | ((i & 32) / 8) | ((i & 2) * 4));
        pixel_mode[0][i][1] = (((i & 128) / 128) | ((i & 8) / 4) | ((i & 32) / 8) | ((i & 2) * 4));
        pixel_mode[0][i][2] = (((i & 128) / 128) | ((i & 8) / 4) | ((i & 32) / 8) | ((i & 2) * 4));
        pixel_mode[0][i][3] = (((i & 128) / 128) | ((i & 8) / 4) | ((i & 32) / 8) | ((i & 2) * 4));
        pixel_mode[0][i][4] = (((i & 64) / 64) | ((i & 4) / 2) | ((i & 16) / 4) | ((i & 1) * 8));
        pixel_mode[0][i][5] = (((i & 64) / 64) | ((i & 4) / 2) | ((i & 16) / 4) | ((i & 1) * 8));
        pixel_mode[0][i][6] = (((i & 64) / 64) | ((i & 4) / 2) | ((i & 16) / 4) | ((i & 1) * 8));
        pixel_mode[0][i][7] = (((i & 64) / 64) | ((i & 4) / 2) | ((i & 16) / 4) | ((i & 1) * 8));
        // mode 1
        pixel_mode[1][i][0] = (((i & 128) / 128) | ((i & 8) / 4));
        pixel_mode[1][i][1] = (((i & 128) / 128) | ((i & 8) / 4));
        pixel_mode[1][i][2] = (((i & 64) / 64) | ((i & 4) / 2));
        pixel_mode[1][i][3] = (((i & 64) / 64) | ((i & 4) / 2));
        pixel_mode[1][i][4] = (((i & 32) / 32) | (i & 2));
        pixel_mode[1][i][5] = (((i & 32) / 32) | (i & 2));
        pixel_mode[1][i][6] = (((i & 16) / 16) | ((i & 1) * 2));
        pixel_mode[1][i][7] = (((i & 16) / 16) | ((i & 1) * 2));
        // mode 2
        pixel_mode[2][i][0] = (((i & 128) / 128));
        pixel_mode[2][i][1] = (((i & 64) / 64));
        pixel_mode[2][i][2] = (((i & 32) / 32));
        pixel_mode[2][i][3] = (((i & 16) / 16));
        pixel_mode[2][i][4] = (((i & 8) / 8));
        pixel_mode[2][i][5] = (((i & 4) / 4));
        pixel_mode[2][i][6] = (((i & 2) / 2));
        pixel_mode[2][i][7] = ((i & 1));
        // mode 3
        pixel_mode[3][i][0] = (((i & 128) / 128) | ((i & 8) / 4));
        pixel_mode[3][i][1] = (((i & 128) / 128) | ((i & 8) / 4));
        pixel_mode[3][i][2] = (((i & 128) / 128) | ((i & 8) / 4));
        pixel_mode[3][i][3] = (((i & 128) / 128) | ((i & 8) / 4));
        pixel_mode[3][i][4] = (((i & 64) / 64) | ((i & 4) / 2));
        pixel_mode[3][i][5] = (((i & 64) / 64) | ((i & 4) / 2));
        pixel_mode[3][i][6] = (((i & 64) / 64) | ((i & 4) / 2));
        pixel_mode[3][i][7] = (((i & 64) / 64) | ((i & 4) / 2));
    }

    // colour
    original_colours[ 0].r = 127; original_colours[ 0].g = 127; original_colours[ 0].b = 127;
    original_colours[ 1].r = 127; original_colours[ 1].g = 127; original_colours[ 1].b = 127;
    original_colours[ 2].r = 000; original_colours[ 2].g = 255; original_colours[ 2].b = 127;
    original_colours[ 3].r = 255; original_colours[ 3].g = 255; original_colours[ 3].b = 127;
    original_colours[ 4].r = 000; original_colours[ 4].g = 000; original_colours[ 4].b = 127;
    original_colours[ 5].r = 255; original_colours[ 5].g = 000; original_colours[ 5].b = 127;
    original_colours[ 6].r = 000; original_colours[ 6].g = 127; original_colours[ 6].b = 127;
    original_colours[ 7].r = 255; original_colours[ 7].g = 127; original_colours[ 7].b = 127;
    original_colours[ 8].r = 255; original_colours[ 8].g = 000; original_colours[ 8].b = 127;
    original_colours[ 9].r = 255; original_colours[ 9].g = 255; original_colours[ 9].b = 127;
    original_colours[10].r = 255; original_colours[10].g = 255; original_colours[10].b = 000;
    original_colours[11].r = 255; original_colours[11].g = 255; original_colours[11].b = 255;
    original_colours[12].r = 255; original_colours[12].g = 000; original_colours[12].b = 000;
    original_colours[13].r = 255; original_colours[13].g = 000; original_colours[13].b = 255;
    original_colours[14].r = 255; original_colours[14].g = 127; original_colours[14].b = 000;
    original_colours[15].r = 255; original_colours[15].g = 127; original_colours[15].b = 255;
    original_colours[16].r = 000; original_colours[16].g = 000; original_colours[16].b = 127;
    original_colours[17].r = 000; original_colours[17].g = 255; original_colours[17].b = 127;
    original_colours[18].r = 000; original_colours[18].g = 255; original_colours[18].b = 000;
    original_colours[19].r = 000; original_colours[19].g = 255; original_colours[19].b = 255;
    original_colours[20].r = 000; original_colours[20].g = 000; original_colours[20].b = 000;
    original_colours[21].r = 000; original_colours[21].g = 000; original_colours[21].b = 255;
    original_colours[22].r = 000; original_colours[22].g = 127; original_colours[22].b = 000;
    original_colours[23].r = 000; original_colours[23].g = 127; original_colours[23].b = 255;
    original_colours[24].r = 127; original_colours[24].g = 000; original_colours[24].b = 127;
    original_colours[25].r = 127; original_colours[25].g = 255; original_colours[25].b = 127;
    original_colours[26].r = 127; original_colours[26].g = 255; original_colours[26].b = 000;
    original_colours[27].r = 127; original_colours[27].g = 255; original_colours[27].b = 255;
    original_colours[28].r = 127; original_colours[28].g = 000; original_colours[28].b = 000;
    original_colours[29].r = 127; original_colours[29].g = 000; original_colours[29].b = 255;
    original_colours[30].r = 127; original_colours[30].g = 127; original_colours[30].b = 000;
    original_colours[31].r = 127; original_colours[31].g = 127; original_colours[31].b = 255;

    reset();
}

void GateArray::reset() {
    // clear colour buffer
    for (int i = 0; i < 32; i++) {
        working_palette[i] = 0;
        working_colours[i] = black_colour;
    }
    border_colour = black_colour;
    border_palette = 0;

    // reset gate array
    upper_disabled = 0;
    os_disabled = 0;
    int_delay = 0;
    requested_scr_mode = 0;
    scr_mode = 0;
    sl_count = 0;
    border_col_selection = 0;
    pen_number = 0;
    expansions_rom = 0;
    ram_banking = 0;
    selected_bank = 0;
    rom_config = 0;
    hs_count = 0;

    arrange_access_blocks();
}

void GateArray::set_cpc_brand(Brand brand) {
    cpc_brand = brand << 1;
}

GateArray::Brand GateArray::get_cpc_brand() const {
    return static_cast<Brand>(cpc_brand >> 1);
}

void GateArray::set_palette_colour(byte pen, byte colour)
{
    colour &= 0x1f;

    if (pen < 16) {
        working_palette[pen] = colour;
        working_colours[pen] = original_colours[colour];
    } else if (pen == 16) {
        border_palette = colour;
        border_colour = original_colours[colour];
    }
}

void GateArray::set_screen_mode(byte mode)
{
    mode &= 0x03;
    requested_scr_mode = mode;
    scr_mode = mode;
    rom_config = static_cast<byte>((rom_config & 0xfc) | mode);
}

void GateArray::arrange_access_blocks() {
    // Entries 4–7 refer to the four banks in the selected expansion group.
    static constexpr word ram_banks[8][4] = {
        {0, 1, 2, 3},
        {0, 1, 2, 7},
        {4, 5, 6, 7},
        {0, 3, 2, 7},
        {0, 4, 2, 3},
        {0, 5, 2, 3},
        {0, 6, 2, 3},
        {0, 7, 2, 3},
    };
    for (int page = 0; page < 4; ++page) {
        const word base_bank = ram_banks[ram_banking][page];
        const word bank = base_bank + (base_bank >= 4 ? selected_bank : 0);
        memory.page_read[page] = bank;
        memory.page_write[page] = bank;
    }

    // lower rom
    if (!os_disabled) {
        memory.page_read[0] = Memory::OsRom;
    }

    // upper rom
    if (!upper_disabled) {
        memory.page_read[3] = Memory::ExpansionRomBegin + expansions_rom;
    }
}