#ifndef _DEBUGGER_HPP_
#define _DEBUGGER_HPP_

#include "Types.hpp"
#include "Memory.hpp"
#include "DebuggerDisassemblySettings.hpp"
#include "DebuggerMemoryView.hpp"

#include <optional>
#include <string>
#include <vector>

struct DebuggerSnapshot;

class Debugger {
    friend class CPC;
    friend class Z80;

private:
    void capture_memory_views(DebuggerSnapshot& snapshot, word disassembly_address, int disassembly_line_count,
                                  word stack_address, int stack_line_count, word hexdump_address, int hexdump_line_count);

    Debugger(const Debugger&);
    Debugger& operator=(const Debugger&);

public:
    typedef struct {
        char str_out_address[5];            // 0000
        char str_out_hexcode[14];           // 00 00 00 00
        char str_out_opcode[6];             // RLCA
        char str_out_parameter[24];         // 4,(IX+&FF)->C
        char str_out_remark[6];             // ....
        word next_address;
    } disassembly_t;

    Debugger(Memory& memory);

    void toggle_breakpoint(word address);
    void disassemble(word in_address, disassembly_t *out_data);
    byte read_debug_byte(word address);
    word read_debug_word(word address);
    void write_debug_byte(word address, byte value);
    std::optional<word> find_debug_bytes(const std::vector<byte>& pattern,
                                         word after_address);
    std::vector<byte> read_debug_bytes(word from, word to);
    void write_debug_bytes(word address, const std::vector<byte>& data);
    std::optional<std::vector<byte>> assemble_instruction(
        word address, const std::string& instruction,
        std::string& error_message) const;
    const DebuggerDisassemblySettings& get_disassembly_settings() const;
    void set_disassembly_settings(const DebuggerDisassemblySettings& settings);
    const DebuggerMemoryViewState& get_memory_view_state() const;
    void set_memory_view_state(const DebuggerMemoryViewState& state);

private:
    char make_byte_char(byte value);
    void disassemble(word in_address, disassembly_t *out_data, bool cpu_fetch);
    byte get_byte_debug(word address);
    int get_debug_page(word address) const;
    int is_walkpoint(word address);
    int is_breakpoint(word address);
    void set_walkpoint(word address);

    Memory& memory;
    int _internal_debug;
    int _jpjr;
    int _ret;
    word stepover_address;
    int stepover;
    int stepout;
    int bp_break_at_pc;
    int bp_stepover_sp;
    word temp_addr;
    DebuggerDisassemblySettings disassembly_settings;
    DebuggerMemoryViewState memory_view_state;

    static const int DisassemblyOpLen = 18;
    typedef unsigned char mnemonic_code_t[256][DisassemblyOpLen];

    static const mnemonic_code_t mnemonicsZ80;
    static const mnemonic_code_t mnemonicsCB;
    static const mnemonic_code_t mnemonicsED;
    static const mnemonic_code_t mnemonicsDD;
    static const mnemonic_code_t mnemonicsDDCB;
    static const mnemonic_code_t mnemonicsDDCB_;
    static const mnemonic_code_t mnemonicsFD;
    static const mnemonic_code_t mnemonicsFDCB;
    static const mnemonic_code_t mnemonicsFDCB_;
    static const mnemonic_code_t mnemonics8080;
};

#endif
