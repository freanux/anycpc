#ifndef _GATEARRAY_HPP_
#define _GATEARRAY_HPP_

#include "Types.hpp"
#include "Memory.hpp"

class GateArray {
    friend class CRTC;
    friend class CPC;
    friend class Z80;

private:
    GateArray(const GateArray&);
    GateArray& operator=(const GateArray&);

public:
    enum Brand {
        BrandIsp = 0,
        BrandTriumph,
        BrandSaisho,
        BrandSolavox,
        BrandAwa,
        BrandSchneider,
        BrandOrion,
        BrandAmstrad
    };

    GateArray(Memory& memory);

    void reset();
    void set_cpc_brand(Brand brand);
    Brand get_cpc_brand() const;

    void set_palette_colour(byte pen, byte colour);
    void set_screen_mode(byte mode);

protected:
    void arrange_access_blocks();

private:
    Memory& memory;
    byte cpc_brand;

    rgb_t original_colours[32];

    int border_col_selection;
    byte pen_number;
    byte int_delay;
    byte requested_scr_mode;
    byte scr_mode;
    byte sl_count;
    byte hs_count;
    byte expansions_rom;
    byte upper_disabled;
    byte os_disabled;
    byte ram_banking;
    byte selected_bank;
    byte rom_config;
    byte pixel_mode[4][256][9];
    rgb_t working_colours[32];
    rgb_t black_colour;
    byte working_palette[32];
    rgb_t border_colour;
    byte border_palette;
};

#endif