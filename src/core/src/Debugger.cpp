#include "Debugger.hpp"
#include "DebuggerSnapshot.hpp"

#include <cctype>
#include <cstring>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace {

struct AssemblyOperand {
    char kind = 0;
    long long value = 0;
    bool index_displacement = false;
};

std::string canonical_mnemonic(const std::string& text) {
    std::string result;
    result.reserve(text.size());
    size_t position = 0;
    while (position < text.size() &&
           std::isspace(static_cast<unsigned char>(text[position]))) {
        ++position;
    }
    while (position < text.size() &&
           !std::isspace(static_cast<unsigned char>(text[position]))) {
        result.push_back(static_cast<char>(std::toupper(
            static_cast<unsigned char>(text[position++]))));
    }
    while (position < text.size() &&
           std::isspace(static_cast<unsigned char>(text[position]))) {
        ++position;
    }
    if (position < text.size()) result.push_back(' ');
    for (; position < text.size(); ++position) {
        const unsigned char character =
            static_cast<unsigned char>(text[position]);
        if (!std::isspace(character)) {
            result.push_back(static_cast<char>(std::toupper(character)));
        }
    }
    return result;
}

bool parse_assembly_number(const std::string& text, long long& value) {
    if (text.empty()) return false;

    size_t position = 0;
    bool negative = false;
    if (text[position] == '+' || text[position] == '-') {
        negative = text[position] == '-';
        if (++position == text.size()) return false;
    }

    int base = 10;
    if (text[position] == '&' || text[position] == '$') {
        base = 16;
        if (++position == text.size()) return false;
    } else if (position + 1 < text.size() && text[position] == '0' &&
               text[position + 1] == 'X') {
        base = 16;
        position += 2;
        if (position == text.size()) return false;
    }

    size_t end = text.size();
    if (end > position && text[end - 1] == 'H') {
        base = 16;
        --end;
        if (end == position) return false;
    }

    unsigned long long magnitude = 0;
    for (; position < end; ++position) {
        const unsigned char character =
            static_cast<unsigned char>(text[position]);
        int digit = -1;
        if (character >= '0' && character <= '9') {
            digit = character - '0';
        } else if (character >= 'A' && character <= 'F') {
            digit = character - 'A' + 10;
        }
        if (digit < 0 || digit >= base) return false;
        if (magnitude >
            (std::numeric_limits<unsigned long long>::max() - digit) /
                static_cast<unsigned int>(base)) {
            return false;
        }
        magnitude = magnitude * static_cast<unsigned int>(base) + digit;
    }

    if (negative) {
        const unsigned long long maximum_negative =
            static_cast<unsigned long long>(
                std::numeric_limits<long long>::max()) + 1;
        if (magnitude > maximum_negative) return false;
        value = magnitude == maximum_negative
            ? std::numeric_limits<long long>::min()
            : -static_cast<long long>(magnitude);
    } else {
        if (magnitude > static_cast<unsigned long long>(
                            std::numeric_limits<long long>::max())) {
            return false;
        }
        value = static_cast<long long>(magnitude);
    }
    return true;
}

bool match_mnemonic_from(const std::string& input, const std::string& pattern,
                         size_t input_position, size_t pattern_position,
                         std::vector<AssemblyOperand>& operands) {
    if (pattern_position == pattern.size()) {
        return input_position == input.size();
    }

    if (pattern_position + 1 < pattern.size() &&
        pattern[pattern_position] == '#' &&
        (pattern[pattern_position + 1] == '&' ||
         pattern[pattern_position + 1] == '*' ||
         pattern[pattern_position + 1] == '@')) {
        const char kind = pattern[pattern_position + 1];
        const bool index_displacement = kind == '@' && pattern_position >= 2 &&
            (pattern.compare(pattern_position - 2, 2, "IX") == 0 ||
             pattern.compare(pattern_position - 2, 2, "IY") == 0);

        for (size_t end = input_position + 1; end <= input.size(); ++end) {
            const std::string number = input.substr(input_position,
                                                    end - input_position);
            if (index_displacement && number[0] != '+' && number[0] != '-') {
                continue;
            }
            long long value = 0;
            if (!parse_assembly_number(number, value)) continue;

            operands.push_back({kind, value, index_displacement});
            if (match_mnemonic_from(input, pattern, end,
                                    pattern_position + 2, operands)) {
                return true;
            }
            operands.pop_back();
        }
        return false;
    }

    return input_position < input.size() &&
           input[input_position] == pattern[pattern_position] &&
           match_mnemonic_from(input, pattern, input_position + 1,
                               pattern_position + 1, operands);
}

bool match_mnemonic(const std::string& input, const unsigned char *raw_pattern,
                    std::vector<AssemblyOperand>& operands) {
    const std::string pattern = canonical_mnemonic(
        reinterpret_cast<const char *>(raw_pattern));
    if (pattern == "???") return false;
    operands.clear();
    return match_mnemonic_from(input, pattern, 0, 0, operands);
}

std::optional<byte> parse_data_byte(const std::string& input) {
    size_t operand_position = std::string::npos;
    if (input.rfind("DEFB ", 0) == 0) {
        operand_position = 5;
    } else if (input.rfind("DB ", 0) == 0) {
        operand_position = 3;
    }
    if (operand_position == std::string::npos ||
        operand_position == input.size()) {
        return std::nullopt;
    }
    long long value = 0;
    if (!parse_assembly_number(input.substr(operand_position), value) ||
        value < 0 || value > 255) {
        return std::nullopt;
    }
    return static_cast<byte>(value);
}

std::optional<byte> parse_rst_opcode(const std::string& input) {
    if (input.rfind("RST ", 0) != 0 || input.size() == 4) {
        return std::nullopt;
    }
    long long value = 0;
    if (!parse_assembly_number(input.substr(4), value)) {
        return std::nullopt;
    }
    if (value >= 0 && value < 8) value *= 8;
    if (value < 0 || value > 56 || (value & 7) != 0) {
        return std::nullopt;
    }
    return static_cast<byte>(0xc7 + value);
}

std::vector<std::string> mnemonic_candidates(
    const std::string& input, DebuggerDisassemblyPlatform platform) {
    std::vector<std::string> result{input};
    if (platform == DebuggerDisassemblyPlatform::ZilogZ80) {
        static const char *AccumulatorOperations[] = {
            "ADD", "ADC", "SUB", "SBC", "AND", "XOR", "OR", "CP"
        };
        for (const char *operation : AccumulatorOperations) {
            const std::string prefix = std::string(operation) + " A,";
            if (input.rfind(prefix, 0) == 0) {
                result.push_back(std::string(operation) + " " +
                                 input.substr(prefix.size()));
                break;
            }
        }
        if (input == "JP (HL)") result.push_back("LD PC,HL");
        if (input == "EX HL,(SP)") result.push_back("EX (SP),HL");
        if (input == "EX HL,DE") result.push_back("EX DE,HL");
    } else {
        if (input == "POP A") result.push_back("POP PSW");
        if (input == "PUSH A") result.push_back("PUSH PSW");
    }
    return result;
}

} // namespace

const Debugger::mnemonic_code_t Debugger::mnemonicsZ80 = {
    ("NOP"), ("LD BC,#&"), ("LD (BC),A"), ("INC BC"), ("INC B"), ("DEC B"), ("LD B,#*"),
    ("RLCA"), ("EX AF,AF'"), ("ADD HL,BC"), ("LD A,(BC)"), ("DEC BC"), ("INC C"), ("DEC C"),
    ("LD C,#*"), ("RRCA"), ("DJNZ #@"), ("LD DE,#&"), ("LD (DE),A"), ("INC DE"), ("INC D"),
    ("DEC D"), ("LD D,#*"), ("RLA"), ("JR #@"), ("ADD HL,DE"), ("LD A,(DE)"), ("DEC DE"),
    ("INC E"), ("DEC E"), ("LD E,#*"), ("RRA"), ("JR NZ,#@"), ("LD HL,#&"), ("LD (#&),HL"),
    ("INC HL"), ("INC H"), ("DEC H"), ("LD H,#*"), ("DAA"), ("JR Z,#@"), ("ADD HL,HL"),
    ("LD HL,(#&)"), ("DEC HL"), ("INC L"), ("DEC L"), ("LD L,#*"), ("CPL"), ("JR NC,#@"),
    ("LD SP,#&"), ("LD (#&),A"), ("INC SP"), ("INC (HL)"), ("DEC (HL)"), ("LD (HL),#*"), ("SCF"),
    ("JR C,#@"), ("ADD HL,SP"), ("LD A,(#&)"), ("DEC SP"), ("INC A"), ("DEC A"), ("LD A,#*"),
    ("CCF"), ("LD B,B"), ("LD B,C"), ("LD B,D"), ("LD B,E"), ("LD B,H"), ("LD B,L"),
    ("LD B,(HL)"), ("LD B,A"), ("LD C,B"), ("LD C,C"), ("LD C,D"), ("LD C,E"), ("LD C,H"),
    ("LD C,L"), ("LD C,(HL)"), ("LD C,A"), ("LD D,B"), ("LD D,C"), ("LD D,D"), ("LD D,E"),
    ("LD D,H"), ("LD D,L"), ("LD D,(HL)"), ("LD D,A"), ("LD E,B"), ("LD E,C"), ("LD E,D"),
    ("LD E,E"), ("LD E,H"), ("LD E,L"), ("LD E,(HL)"), ("LD E,A"), ("LD H,B"), ("LD H,C"),
    ("LD H,D"), ("LD H,E"), ("LD H,H"), ("LD H,L"), ("LD H,(HL)"), ("LD H,A"), ("LD L,B"),
    ("LD L,C"), ("LD L,D"), ("LD L,E"), ("LD L,H"), ("LD L,L"), ("LD L,(HL)"), ("LD L,A"),
    ("LD (HL),B"), ("LD (HL),C"), ("LD (HL),D"), ("LD (HL),E"), ("LD (HL),H"), ("LD (HL),L"), ("HALT"),
    ("LD (HL),A"), ("LD A,B"), ("LD A,C"), ("LD A,D"), ("LD A,E"), ("LD A,H"), ("LD A,L"),
    ("LD A,(HL)"), ("LD A,A"), ("ADD B"), ("ADD C"), ("ADD D"), ("ADD E"), ("ADD H"),
    ("ADD L"), ("ADD (HL)"), ("ADD A"), ("ADC B"), ("ADC C"), ("ADC D"), ("ADC E"),
    ("ADC H"), ("ADC L"), ("ADC (HL)"), ("ADC A"), ("SUB B"), ("SUB C"), ("SUB D"),
    ("SUB E"), ("SUB H"), ("SUB L"), ("SUB (HL)"), ("SUB A"), ("SBC B"), ("SBC C"),
    ("SBC D"), ("SBC E"), ("SBC H"), ("SBC L"), ("SBC (HL)"), ("SBC A"), ("AND B"),
    ("AND C"), ("AND D"), ("AND E"), ("AND H"), ("AND L"), ("AND (HL)"), ("AND A"),
    ("XOR B"), ("XOR C"), ("XOR D"), ("XOR E"), ("XOR H"), ("XOR L"), ("XOR (HL)"),
    ("XOR A"), ("OR B"), ("OR C"), ("OR D"), ("OR E"), ("OR H"), ("OR L"),
    ("OR (HL)"), ("OR A"), ("CP B"), ("CP C"), ("CP D"), ("CP E"), ("CP H"),
    ("CP L"), ("CP (HL)"), ("CP A"), ("RET NZ"), ("POP BC"), ("JP NZ,#&"), ("JP #&"),
    ("CALL NZ,#&"), ("PUSH BC"), ("ADD #*"), ("RST &00"), ("RET Z"), ("RET"), ("JP Z,#&"),
    ("???"), ("CALL Z,#&"), ("CALL #&"), ("ADC #*"), ("RST &08"), ("RET NC"), ("POP DE"),
    ("JP NC,#&"), ("OUT (#*),A"), ("CALL NC,#&"), ("PUSH DE"), ("SUB #*"), ("RST &10"), ("RET C"),
    ("EXX"), ("JP C,#&"), ("IN A,(#*)"), ("CALL C,#&"), ("???"), ("SBC #*"), ("RST &18"),
    ("RET PO"), ("POP HL"), ("JP PO,#&"), ("EX (SP),HL"), ("CALL PO,#&"), ("PUSH HL"), ("AND #*"),
    ("RST &20"), ("RET PE"), ("LD PC,HL"), ("JP PE,#&"), ("EX DE,HL"), ("CALL PE,#&"), ("???"),
    ("XOR #*"), ("RST &28"), ("RET P"), ("POP AF"), ("JP P,#&"), ("DI"), ("CALL P,#&"),
    ("PUSH AF"), ("OR #*"), ("RST &30"), ("RET M"), ("LD SP,HL"), ("JP M,#&"), ("EI"),
    ("CALL M,#&"), ("???"), ("CP #*"), ("RST &38")
};

const Debugger::mnemonic_code_t Debugger::mnemonicsCB = {
    ("RLC B"), ("RLC C"), ("RLC D"), ("RLC E"), ("RLC H"), ("RLC L"), ("RLC (HL)"),
    ("RLC A"), ("RRC B"), ("RRC C"), ("RRC D"), ("RRC E"), ("RRC H"), ("RRC L"),
    ("RRC (HL)"), ("RRC A"), ("RL B"), ("RL C"), ("RL D"), ("RL E"), ("RL H"),
    ("RL L"), ("RL (HL)"), ("RL A"), ("RR B"), ("RR C"), ("RR D"), ("RR E"),
    ("RR H"), ("RR L"), ("RR (HL)"), ("RR A"), ("SLA B"), ("SLA C"), ("SLA D"),
    ("SLA E"), ("SLA H"), ("SLA L"), ("SLA (HL)"), ("SLA A"), ("SRA B"), ("SRA C"),
    ("SRA D"), ("SRA E"), ("SRA H"), ("SRA L"), ("SRA (HL)"), ("SRA A"), ("SLL B"),
    ("SLL C"), ("SLL D"), ("SLL E"), ("SLL H"), ("SLL L"), ("SLL (HL)"), ("SLL A"),
    ("SRL B"), ("SRL C"), ("SRL D"), ("SRL E"), ("SRL H"), ("SRL L"), ("SRL (HL)"),
    ("SRL A"), ("BIT 0,B"), ("BIT 0,C"), ("BIT 0,D"), ("BIT 0,E"), ("BIT 0,H"), ("BIT 0,L"),
    ("BIT 0,(HL)"), ("BIT 0,A"), ("BIT 1,B"), ("BIT 1,C"), ("BIT 1,D"), ("BIT 1,E"), ("BIT 1,H"),
    ("BIT 1,L"), ("BIT 1,(HL)"), ("BIT 1,A"), ("BIT 2,B"), ("BIT 2,C"), ("BIT 2,D"), ("BIT 2,E"),
    ("BIT 2,H"), ("BIT 2,L"), ("BIT 2,(HL)"), ("BIT 2,A"), ("BIT 3,B"), ("BIT 3,C"), ("BIT 3,D"),
    ("BIT 3,E"), ("BIT 3,H"), ("BIT 3,L"), ("BIT 3,(HL)"), ("BIT 3,A"), ("BIT 4,B"), ("BIT 4,C"),
    ("BIT 4,D"), ("BIT 4,E"), ("BIT 4,H"), ("BIT 4,L"), ("BIT 4,(HL)"), ("BIT 4,A"), ("BIT 5,B"),
    ("BIT 5,C"), ("BIT 5,D"), ("BIT 5,E"), ("BIT 5,H"), ("BIT 5,L"), ("BIT 5,(HL)"), ("BIT 5,A"),
    ("BIT 6,B"), ("BIT 6,C"), ("BIT 6,D"), ("BIT 6,E"), ("BIT 6,H"), ("BIT 6,L"), ("BIT 6,(HL)"),
    ("BIT 6,A"), ("BIT 7,B"), ("BIT 7,C"), ("BIT 7,D"), ("BIT 7,E"), ("BIT 7,H"), ("BIT 7,L"),
    ("BIT 7,(HL)"), ("BIT 7,A"), ("RES 0,B"), ("RES 0,C"), ("RES 0,D"), ("RES 0,E"), ("RES 0,H"),
    ("RES 0,L"), ("RES 0,(HL)"), ("RES 0,A"), ("RES 1,B"), ("RES 1,C"), ("RES 1,D"), ("RES 1,E"),
    ("RES 1,H"), ("RES 1,L"), ("RES 1,(HL)"), ("RES 1,A"), ("RES 2,B"), ("RES 2,C"), ("RES 2,D"),
    ("RES 2,E"), ("RES 2,H"), ("RES 2,L"), ("RES 2,(HL)"), ("RES 2,A"), ("RES 3,B"), ("RES 3,C"),
    ("RES 3,D"), ("RES 3,E"), ("RES 3,H"), ("RES 3,L"), ("RES 3,(HL)"), ("RES 3,A"), ("RES 4,B"),
    ("RES 4,C"), ("RES 4,D"), ("RES 4,E"), ("RES 4,H"), ("RES 4,L"), ("RES 4,(HL)"), ("RES 4,A"),
    ("RES 5,B"), ("RES 5,C"), ("RES 5,D"), ("RES 5,E"), ("RES 5,H"), ("RES 5,L"), ("RES 5,(HL)"),
    ("RES 5,A"), ("RES 6,B"), ("RES 6,C"), ("RES 6,D"), ("RES 6,E"), ("RES 6,H"), ("RES 6,L"),
    ("RES 6,(HL)"), ("RES 6,A"), ("RES 7,B"), ("RES 7,C"), ("RES 7,D"), ("RES 7,E"), ("RES 7,H"),
    ("RES 7,L"), ("RES 7,(HL)"), ("RES 7,A"), ("SET 0,B"), ("SET 0,C"), ("SET 0,D"), ("SET 0,E"),
    ("SET 0,H"), ("SET 0,L"), ("SET 0,(HL)"), ("SET 0,A"), ("SET 1,B"), ("SET 1,C"), ("SET 1,D"),
    ("SET 1,E"), ("SET 1,H"), ("SET 1,L"), ("SET 1,(HL)"), ("SET 1,A"), ("SET 2,B"), ("SET 2,C"),
    ("SET 2,D"), ("SET 2,E"), ("SET 2,H"), ("SET 2,L"), ("SET 2,(HL)"), ("SET 2,A"), ("SET 3,B"),
    ("SET 3,C"), ("SET 3,D"), ("SET 3,E"), ("SET 3,H"), ("SET 3,L"), ("SET 3,(HL)"), ("SET 3,A"),
    ("SET 4,B"), ("SET 4,C"), ("SET 4,D"), ("SET 4,E"), ("SET 4,H"), ("SET 4,L"), ("SET 4,(HL)"),
    ("SET 4,A"), ("SET 5,B"), ("SET 5,C"), ("SET 5,D"), ("SET 5,E"), ("SET 5,H"), ("SET 5,L"),
    ("SET 5,(HL)"), ("SET 5,A"), ("SET 6,B"), ("SET 6,C"), ("SET 6,D"), ("SET 6,E"), ("SET 6,H"),
    ("SET 6,L"), ("SET 6,(HL)"), ("SET 6,A"), ("SET 7,B"), ("SET 7,C"), ("SET 7,D"), ("SET 7,E"),
    ("SET 7,H"), ("SET 7,L"), ("SET 7,(HL)"), ("SET 7,A")
};

const Debugger::mnemonic_code_t Debugger::mnemonicsED = {
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("IN B,(C)"), ("OUT (C),B"), ("SBC HL,BC"), ("LD (#&),BC"), ("NEG"), ("RETN"),
    ("IM 0"), ("LD I,A"), ("IN C,(C)"), ("OUT (C),C"), ("ADC HL,BC"), ("LD BC,(#&)"), ("NEG"),
    ("RETI"), ("IM 0?"), ("LD R,A"), ("IN D,(C)"), ("OUT (C),D"), ("SBC HL,DE"), ("LD (#&),DE"),
    ("NEG"), ("RETN"), ("IM 1"), ("LD A,I"), ("IN E,(C)"), ("OUT (C),E"), ("ADC HL,DE"),
    ("LD DE,(#&)"), ("NEG"), ("RETI"), ("IM 2"), ("LD A,R"), ("IN H,(C)"), ("OUT (C),H"),
    ("SBC HL,HL"), ("LD (#&),HL"), ("NEG"), ("RETN"), ("IM 0"), ("RRD"), ("IN L,(C)"),
    ("OUT (C),L"), ("ADC HL,HL"), ("LD HL,(#&)"), ("NEG"), ("RETI"), ("IM 0?"), ("RLD"),
    ("IN F,(C)"), ("OUT (C),0"), ("SBC HL,SP"), ("LD (#&),SP"), ("NEG"), ("RETN"), ("IM 1"),
    ("NOP"), ("IN A,(C)"), ("OUT (C),A"), ("ADC HL,SP"), ("LD SP,(#&)"), ("NEG"), ("RETI"),
    ("IM 2"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("LDI"),
    ("CPI"), ("INI"), ("OUTI"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("LDD"), ("CPD"), ("IND"), ("OUTD"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("LDIR"), ("CPIR"), ("INIR"), ("OTIR"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("LDDR"), ("CPDR"), ("INDR"), ("OTDR"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"), ("NOP"),
    ("NOP"), ("NOP"), ("NOP"), ("NOP")
};

const Debugger::mnemonic_code_t Debugger::mnemonicsDD = {
    ("NOP"), ("LD BC,#&"), ("LD (BC),A"), ("INC BC"), ("INC B"), ("DEC B"), ("LD B,#*"),
    ("RLCA"), ("EX AF,AF'"), ("ADD IX,BC"), ("LD A,(BC)"), ("DEC BC"), ("INC C"), ("DEC C"),
    ("LD C,#*"), ("RRCA"), ("DJNZ #@"), ("LD DE,#&"), ("LD (DE),A"), ("INC DE"), ("INC D"),
    ("DEC D"), ("LD D,#*"), ("RLA"), ("JR #@"), ("ADD IX,DE"), ("LD A,(DE)"), ("DEC DE"),
    ("INC E"), ("DEC E"), ("LD E,#*"), ("RRA"), ("JR NZ,#@"), ("LD IX,#&"), ("LD (#&),IX"),
    ("INC IX"), ("INC XH"), ("DEC XH"), ("LD XH,#*"), ("DAA"), ("JR Z,#@"), ("ADD IX,IX"),
    ("LD IX,(#&)"), ("DEC IX"), ("INC XL"), ("DEC XL"), ("LD XL,#*"), ("CPL"), ("JR NC,#@"),
    ("LD SP,#&"), ("LD (#&),A"), ("INC SP"), ("INC (IX#@)"), ("DEC (IX#@)"), ("LD (IX#@),#*"), ("SCF"),
    ("JR C,#@"), ("ADD IX,SP"), ("LD A,(#&)"), ("DEC SP"), ("INC A"), ("DEC A"), ("LD A,#*"),
    ("CCF"), ("LD B,B"), ("LD B,C"), ("LD B,D"), ("LD B,E"), ("LD B,XH"), ("LD B,XL"),
    ("LD B,(IX#@)"), ("LD B,A"), ("LD C,B"), ("LD C,C"), ("LD C,D"), ("LD C,E"), ("LD C,XH"),
    ("LD C,XL"), ("LD C,(IX#@)"), ("LD C,A"), ("LD D,B"), ("LD D,C"), ("LD D,D"), ("LD D,E"),
    ("LD D,XH"), ("LD D,XL"), ("LD D,(IX#@)"), ("LD D,A"), ("LD E,B"), ("LD E,C"), ("LD E,D"),
    ("LD E,E"), ("LD E,XH"), ("LD E,XL"), ("LD E,(IX#@)"), ("LD E,A"), ("LD XH,B"), ("LD XH,C"),
    ("LD XH,D"), ("LD XH,E"), ("LD XH,XH"), ("LD XH,XL"), ("LD H,(IX#@)"), ("LD XH,A"), ("LD XL,B"),
    ("LD XL,C"), ("LD XL,D"), ("LD XL,E"), ("LD XL,XH"), ("LD XL,XL"), ("LD L,(IX#@)"), ("LD XL,A"),
    ("LD (IX#@),B"), ("LD (IX#@),C"), ("LD (IX#@),D"), ("LD (IX#@),E"), ("LD (IX#@),H"), ("LD (IX#@),L"), ("HALT"),
    ("LD (IX#@),A"), ("LD A,B"), ("LD A,C"), ("LD A,D"), ("LD A,E"), ("LD A,XH"), ("LD A,XL"),
    ("LD A,(IX#@)"), ("LD A,A"), ("ADD B"), ("ADD C"), ("ADD D"), ("ADD E"), ("ADD XH"),
    ("ADD XL"), ("ADD (IX#@)"), ("ADD A"), ("ADC B"), ("ADC C"), ("ADC D"), ("ADC E"),
    ("ADC XH"), ("ADC XL"), ("ADC (IX#@)"), ("ADC A"), ("SUB B"), ("SUB C"), ("SUB D"),
    ("SUB E"), ("SUB XH"), ("SUB XL"), ("SUB (IX#@)"), ("SUB A"), ("SBC B"), ("SBC C"),
    ("SBC D"), ("SBC E"), ("SBC XH"), ("SBC XL"), ("SBC (IX#@)"), ("SBC A"), ("AND B"),
    ("AND C"), ("AND D"), ("AND E"), ("AND XH"), ("AND XL"), ("AND (IX#@)"), ("AND A"),
    ("XOR B"), ("XOR C"), ("XOR D"), ("XOR E"), ("XOR XH"), ("XOR XL"), ("XOR (IX#@)"),
    ("XOR A"), ("OR B"), ("OR C"), ("OR D"), ("OR E"), ("OR XH"), ("OR XL"),
    ("OR (IX#@)"), ("OR A"), ("CP B"), ("CP C"), ("CP D"), ("CP E"), ("CP XH"),
    ("CP XL"), ("CP (IX#@)"), ("CP A"), ("RET NZ"), ("POP BC"), ("JP NZ,#&"), ("JP #&"),
    ("CALL NZ,#&"), ("PUSH BC"), ("ADD #*"), ("RST &00"), ("RET Z"), ("RET"), ("JP Z,#&"),
    ("???"), ("CALL Z,#&"), ("CALL #&"), ("ADC #*"), ("RST &08"), ("RET NC"), ("POP DE"),
    ("JP NC,#&"), ("OUT (#*),A"), ("CALL NC,#&"), ("PUSH DE"), ("SUB #*"), ("RST &10"), ("RET C"),
    ("EXX"), ("JP C,#&"), ("IN A,(#*)"), ("CALL C,#&"), ("???"), ("SBC #*"), ("RST &18"),
    ("RET PO"), ("POP IX"), ("JP PO,#&"), ("EX (SP),IX"), ("CALL PO,#&"), ("PUSH IX"), ("AND #*"),
    ("RST &20"), ("RET PE"), ("LD PC,IX"), ("JP PE,#&"), ("EX DE,IX"), ("CALL PE,#&"), ("???"),
    ("XOR #*"), ("RST &28"), ("RET P"), ("POP AF"), ("JP P,#&"), ("DI"), ("CALL P,#&"),
    ("PUSH AF"), ("OR #*"), ("RST &30"), ("RET M"), ("LD SP,IX"), ("JP M,#&"), ("EI"),
    ("CALL M,#&"), ("???"), ("CP #*"), ("RST &38")
};

const Debugger::mnemonic_code_t Debugger::mnemonicsDDCB = {
    ("RLC (IX#@)->B"), ("RLC (IX#@)->C"), ("RLC (IX#@)->D"), ("RLC (IX#@)->E"), ("RLC (IX#@)->H"), ("RLC (IX#@)->L"), ("RLC (IX#@)"),
    ("RLC (IX#@)->A"), ("RRC (IX#@)->B"), ("RRC (IX#@)->C"), ("RRC (IX#@)->D"), ("RRC (IX#@)->E"), ("RRC (IX#@)->H"), ("RRC (IX#@)->L"),
    ("RRC (IX#@)"), ("RRC (IX#@)->A"), ("RL (IX#@)->B"), ("RL (IX#@)->C"), ("RL (IX#@)->D"), ("RL (IX#@)->E"), ("RL (IX#@)->H"),
    ("RL (IX#@)->L"), ("RL (IX#@)"), ("RL (IX#@)->A"), ("RR (IX#@)->B"), ("RR (IX#@)->C"), ("RR (IX#@)->D"), ("RR (IX#@)->E"),
    ("RR (IX#@)->H"), ("RR (IX#@)->L"), ("RR (IX#@)"), ("RR (IX#@)->A"), ("SLA (IX#@)->B"), ("SLA (IX#@)->C"), ("SLA (IX#@)->D"),
    ("SLA (IX#@)->E"), ("SLA (IX#@)->H"), ("SLA (IX#@)->L"), ("SLA (IX#@)"), ("SLA (IX#@)->A"), ("SRA (IX#@)->B"), ("SRA (IX#@)->C"),
    ("SRA (IX#@)->D"), ("SRA (IX#@)->E"), ("SRA (IX#@)->H"), ("SRA (IX#@)->L"), ("SRA (IX#@)"), ("SRA (IX#@)->A"), ("SLL (IX#@)->B"),
    ("SLL (IX#@)->C"), ("SLL (IX#@)->D"), ("SLL (IX#@)->E"), ("SLL (IX#@)->H"), ("SLL (IX#@)->L"), ("SLL (IX#@)"), ("SLL (IX#@)->A"),
    ("SRL (IX#@)->B"), ("SRL (IX#@)->C"), ("SRL (IX#@)->D"), ("SRL (IX#@)->E"), ("SRL (IX#@)->H"), ("SRL (IX#@)->L"), ("SRL (IX#@)"),
    ("SRL (IX#@)->A"), ("???"), ("???"), ("???"), ("???"), ("???"), ("???"),
    ("BIT 0,(IX#@)"), ("???"), ("???"), ("???"), ("???"), ("???"), ("???"),
    ("???"), ("BIT 1,(IX#@)"), ("???"), ("???"), ("???"), ("???"), ("???"),
    ("???"), ("???"), ("BIT 2,(IX#@)"), ("???"), ("???"), ("???"), ("???"),
    ("???"), ("???"), ("???"), ("BIT 3,(IX#@)"), ("???"), ("???"), ("???"),
    ("???"), ("???"), ("???"), ("???"), ("BIT 4,(IX#@)"), ("???"), ("???"),
    ("???"), ("???"), ("???"), ("???"), ("???"), ("BIT 5,(IX#@)"), ("???"),
    ("???"), ("???"), ("???"), ("???"), ("???"), ("???"), ("BIT 6,(IX#@)"),
    ("???"), ("???"), ("???"), ("???"), ("???"), ("???"), ("???"),
    ("BIT 7,(IX#@)"), ("???"), ("RES 0,(IX#@)->B"), ("RES 0,(IX#@)->C"), ("RES 0,(IX#@)->D"), ("RES 0,(IX#@)->E"), ("RES 0,(IX#@)->H"),
    ("RES 0,(IX#@)->L"), ("RES 0,(IX#@)"), ("RES 0,(IX#@)->A"), ("RES 1,(IX#@)->B"), ("RES 1,(IX#@)->C"), ("RES 1,(IX#@)->D"), ("RES 1,(IX#@)->E"),
    ("RES 1,(IX#@)->H"), ("RES 1,(IX#@)->L"), ("RES 1,(IX#@)"), ("RES 1,(IX#@)->A"), ("RES 2,(IX#@)->B"), ("RES 2,(IX#@)->C"), ("RES 2,(IX#@)->D"),
    ("RES 2,(IX#@)->E"), ("RES 2,(IX#@)->H"), ("RES 2,(IX#@)->L"), ("RES 2,(IX#@)"), ("RES 2,(IX#@)->A"), ("RES 3,(IX#@)->B"), ("RES 3,(IX#@)->C"),
    ("RES 3,(IX#@)->D"), ("RES 3,(IX#@)->E"), ("RES 3,(IX#@)->H"), ("RES 3,(IX#@)->L"), ("RES 3,(IX#@)"), ("RES 3,(IX#@)->A"), ("RES 4,(IX#@)->B"),
    ("RES 4,(IX#@)->C"), ("RES 4,(IX#@)->D"), ("RES 4,(IX#@)->E"), ("RES 4,(IX#@)->H"), ("RES 4,(IX#@)->L"), ("RES 4,(IX#@)"), ("RES 4,(IX#@)->A"),
    ("RES 5,(IX#@)->B"), ("RES 5,(IX#@)->C"), ("RES 5,(IX#@)->D"), ("RES 5,(IX#@)->E"), ("RES 5,(IX#@)->H"), ("RES 5,(IX#@)->L"), ("RES 5,(IX#@)"),
    ("RES 5,(IX#@)->A"), ("RES 6,(IX#@)->B"), ("RES 6,(IX#@)->C"), ("RES 6,(IX#@)->D"), ("RES 6,(IX#@)->E"), ("RES 6,(IX#@)->H"), ("RES 6,(IX#@)->L"),
    ("RES 6,(IX#@)"), ("RES 6,(IX#@)->A"), ("RES 7,(IX#@)->B"), ("RES 7,(IX#@)->C"), ("RES 7,(IX#@)->D"), ("RES 7,(IX#@)->E"), ("RES 7,(IX#@)->H"),
    ("RES 7,(IX#@)->L"), ("RES 7,(IX#@)"), ("RES 7,(IX#@)->A"), ("SET 0,(IX#@)->B"), ("SET 0,(IX#@)->C"), ("SET 0,(IX#@)->D"), ("SET 0,(IX#@)->E"),
    ("SET 0,(IX#@)->H"), ("SET 0,(IX#@)->L"), ("SET 0,(IX#@)"), ("SET 0,(IX#@)->A"), ("SET 1,(IX#@)->B"), ("SET 1,(IX#@)->C"), ("SET 1,(IX#@)->D"),
    ("SET 1,(IX#@)->E"), ("SET 1,(IX#@)->H"), ("SET 1,(IX#@)->L"), ("SET 1,(IX#@)"), ("SET 1,(IX#@)->A"), ("SET 2,(IX#@)->B"), ("SET 2,(IX#@)->C"),
    ("SET 2,(IX#@)->D"), ("SET 2,(IX#@)->E"), ("SET 2,(IX#@)->H"), ("SET 2,(IX#@)->L"), ("SET 2,(IX#@)"), ("SET 2,(IX#@)->A"), ("SET 3,(IX#@)->B"),
    ("SET 3,(IX#@)->C"), ("SET 3,(IX#@)->D"), ("SET 3,(IX#@)->E"), ("SET 3,(IX#@)->H"), ("SET 3,(IX#@)->L"), ("SET 3,(IX#@)"), ("SET 3,(IX#@)->A"),
    ("SET 4,(IX#@)->B"), ("SET 4,(IX#@)->C"), ("SET 4,(IX#@)->D"), ("SET 4,(IX#@)->E"), ("SET 4,(IX#@)->H"), ("SET 4,(IX#@)->L"), ("SET 4,(IX#@)"),
    ("SET 4,(IX#@)->A"), ("SET 5,(IX#@)->B"), ("SET 5,(IX#@)->C"), ("SET 5,(IX#@)->D"), ("SET 5,(IX#@)->E"), ("SET 5,(IX#@)->H"), ("SET 5,(IX#@)->L"),
    ("SET 5,(IX#@)"), ("SET 5,(IX#@)->A"), ("SET 6,(IX#@)->B"), ("SET 6,(IX#@)->C"), ("SET 6,(IX#@)->D"), ("SET 6,(IX#@)->E"), ("SET 6,(IX#@)->H"),
    ("SET 6,(IX#@)->L"), ("SET 6,(IX#@)"), ("SET 6,(IX#@)->A"), ("SET 7,(IX#@)->B"), ("SET 7,(IX#@)->C"), ("SET 7,(IX#@)->D"), ("SET 7,(IX#@)->E"),
    ("SET 7,(IX#@)->H"), ("SET 7,(IX#@)->L"), ("SET 7,(IX#@)"), ("SET 7,(IX#@)->A")
};

const Debugger::mnemonic_code_t Debugger::mnemonicsDDCB_ = {
    ("LD B,RLC (IX#@)"), ("LD C,RLC (IX#@)"), ("LD D,RLC (IX#@)"), ("LD E,RLC (IX#@)"), ("LD H,RLC (IX#@)"), ("LD L,RLC (IX#@)"), ("RLC (IX#@)"),
    ("LD A,RLC (IX#@)"), ("LD B,RRC (IX#@)"), ("LD C,RRC (IX#@)"), ("LD D,RRC (IX#@)"), ("LD E,RRC (IX#@)"), ("LD H,RRC (IX#@)"), ("LD L,RRC (IX#@)"),
    ("RRC (IX#@)"), ("LD A,RRC (IX#@)"), ("LD B,RL (IX#@)"), ("LD C,RL (IX#@)"), ("LD D,RL (IX#@)"), ("LD E,RL (IX#@)"), ("LD H,RL (IX#@)"),
    ("LD L,RL (IX#@)"), ("RL (IX#@)"), ("LD A,RL (IX#@)"), ("LD B,RR (IX#@)"), ("LD C,RR (IX#@)"), ("LD D,RR (IX#@)"), ("LD E,RR (IX#@)"),
    ("LD H,RR (IX#@)"), ("LD L,RR (IX#@)"), ("RR (IX#@)"), ("LD A,RR (IX#@)"), ("LD B,SLA (IX#@)"), ("LD C,SLA (IX#@)"), ("LD D,SLA (IX#@)"),
    ("LD E,SLA (IX#@)"), ("LD H,SLA (IX#@)"), ("LD L,SLA (IX#@)"), ("SLA (IX#@)"), ("LD A,SLA (IX#@)"), ("LD B,SRA (IX#@)"), ("LD C,SRA (IX#@)"),
    ("LD D,SRA (IX#@)"), ("LD E,SRA (IX#@)"), ("LD H,SRA (IX#@)"), ("LD L,SRA (IX#@)"), ("SRA (IX#@)"), ("LD A,SRA (IX#@)"), ("LD B,SLL (IX#@)"),
    ("LD C,SLL (IX#@)"), ("LD D,SLL (IX#@)"), ("LD E,SLL (IX#@)"), ("LD H,SLL (IX#@)"), ("LD L,SLL (IX#@)"), ("SLL (IX#@)"), ("LD A,SLL (IX#@)"),
    ("LD B,SRL (IX#@)"), ("LD C,SRL (IX#@)"), ("LD D,SRL (IX#@)"), ("LD E,SRL (IX#@)"), ("LD H,SRL (IX#@)"), ("LD L,SRL (IX#@)"), ("SRL (IX#@)"),
    ("LD A,SRL (IX#@)"), ("BIT 0,(IX#@)"), ("BIT 0,(IX#@)"), ("BIT 0,(IX#@)"), ("BIT 0,(IX#@)"), ("BIT 0,(IX#@)"), ("BIT 0,(IX#@)"),
    ("BIT 0,(IX#@)"), ("BIT 0,(IX#@)"), ("BIT 1,(IX#@)"), ("BIT 1,(IX#@)"), ("BIT 1,(IX#@)"), ("BIT 1,(IX#@)"), ("BIT 1,(IX#@)"),
    ("BIT 1,(IX#@)"), ("BIT 1,(IX#@)"), ("BIT 1,(IX#@)"), ("BIT 2,(IX#@)"), ("BIT 2,(IX#@)"), ("BIT 2,(IX#@)"), ("BIT 2,(IX#@)"),
    ("BIT 2,(IX#@)"), ("BIT 2,(IX#@)"), ("BIT 2,(IX#@)"), ("BIT 2,(IX#@)"), ("BIT 3,(IX#@)"), ("BIT 3,(IX#@)"), ("BIT 3,(IX#@)"),
    ("BIT 3,(IX#@)"), ("BIT 3,(IX#@)"), ("BIT 3,(IX#@)"), ("BIT 3,(IX#@)"), ("BIT 3,(IX#@)"), ("BIT 4,(IX#@)"), ("BIT 4,(IX#@)"),
    ("BIT 4,(IX#@)"), ("BIT 4,(IX#@)"), ("BIT 4,(IX#@)"), ("BIT 4,(IX#@)"), ("BIT 4,(IX#@)"), ("BIT 4,(IX#@)"), ("BIT 5,(IX#@)"),
    ("BIT 5,(IX#@)"), ("BIT 5,(IX#@)"), ("BIT 5,(IX#@)"), ("BIT 5,(IX#@)"), ("BIT 5,(IX#@)"), ("BIT 5,(IX#@)"), ("BIT 5,(IX#@)"),
    ("BIT 6,(IX#@)"), ("BIT 6,(IX#@)"), ("BIT 6,(IX#@)"), ("BIT 6,(IX#@)"), ("BIT 6,(IX#@)"), ("BIT 6,(IX#@)"), ("BIT 6,(IX#@)"),
    ("BIT 6,(IX#@)"), ("BIT 7,(IX#@)"), ("BIT 7,(IX#@)"), ("BIT 7,(IX#@)"), ("BIT 7,(IX#@)"), ("BIT 7,(IX#@)"), ("BIT 7,(IX#@)"),
    ("BIT 7,(IX#@)"), ("BIT 7,(IX#@)"), ("LD B,RES 0,(IX#@)"), ("LD C,RES 0,(IX#@)"), ("LD D,RES 0,(IX#@)"), ("LD E,RES 0,(IX#@)"), ("LD H,RES 0,(IX#@)"),
    ("LD L,RES 0,(IX#@)"), ("RES 0,(IX#@)"), ("LD A,RES 0,(IX#@)"), ("LD B,RES 1,(IX#@)"), ("LD C,RES 1,(IX#@)"), ("LD D,RES 1,(IX#@)"), ("LD E,RES 1,(IX#@)"),
    ("LD H,RES 1,(IX#@)"), ("LD L,RES 1,(IX#@)"), ("RES 1,(IX#@)"), ("LD A,RES 1,(IX#@)"), ("LD B,RES 2,(IX#@)"), ("LD C,RES 2,(IX#@)"), ("LD D,RES 2,(IX#@)"),
    ("LD E,RES 2,(IX#@)"), ("LD H,RES 2,(IX#@)"), ("LD L,RES 2,(IX#@)"), ("RES 2,(IX#@)"), ("LD A,RES 2,(IX#@)"), ("LD B,RES 3,(IX#@)"), ("LD C,RES 3,(IX#@)"),
    ("LD D,RES 3,(IX#@)"), ("LD E,RES 3,(IX#@)"), ("LD H,RES 3,(IX#@)"), ("LD L,RES 3,(IX#@)"), ("RES 3,(IX#@)"), ("LD A,RES 3,(IX#@)"), ("LD B,RES 4,(IX#@)"),
    ("LD C,RES 4,(IX#@)"), ("LD D,RES 4,(IX#@)"), ("LD E,RES 4,(IX#@)"), ("LD H,RES 4,(IX#@)"), ("LD L,RES 4,(IX#@)"), ("RES 4,(IX#@)"), ("LD A,RES 4,(IX#@)"),
    ("LD B,RES 5,(IX#@)"), ("LD C,RES 5,(IX#@)"), ("LD D,RES 5,(IX#@)"), ("LD E,RES 5,(IX#@)"), ("LD H,RES 5,(IX#@)"), ("LD L,RES 5,(IX#@)"), ("RES 5,(IX#@)"),
    ("LD A,RES 5,(IX#@)"), ("LD B,RES 6,(IX#@)"), ("LD C,RES 6,(IX#@)"), ("LD D,RES 6,(IX#@)"), ("LD E,RES 6,(IX#@)"), ("LD H,RES 6,(IX#@)"), ("LD L,RES 6,(IX#@)"),
    ("RES 6,(IX#@)"), ("LD A,RES 6,(IX#@)"), ("LD B,RES 7,(IX#@)"), ("LD C,RES 7,(IX#@)"), ("LD D,RES 7,(IX#@)"), ("LD E,RES 7,(IX#@)"), ("LD H,RES 7,(IX#@)"),
    ("LD L,RES 7,(IX#@)"), ("RES 7,(IX#@)"), ("LD A,RES 7,(IX#@)"), ("LD B,SET 0,(IX#@)"), ("LD C,SET 0,(IX#@)"), ("LD D,SET 0,(IX#@)"), ("LD E,SET 0,(IX#@)"),
    ("LD H,SET 0,(IX#@)"), ("LD L,SET 0,(IX#@)"), ("SET 0,(IX#@)"), ("LD A,SET 0,(IX#@)"), ("LD B,SET 1,(IX#@)"), ("LD C,SET 1,(IX#@)"), ("LD D,SET 1,(IX#@)"),
    ("LD E,SET 1,(IX#@)"), ("LD H,SET 1,(IX#@)"), ("LD L,SET 1,(IX#@)"), ("SET 1,(IX#@)"), ("LD A,SET 1,(IX#@)"), ("LD B,SET 2,(IX#@)"), ("LD C,SET 2,(IX#@)"),
    ("LD D,SET 2,(IX#@)"), ("LD E,SET 2,(IX#@)"), ("LD H,SET 2,(IX#@)"), ("LD L,SET 2,(IX#@)"), ("SET 2,(IX#@)"), ("LD A,SET 2,(IX#@)"), ("LD B,SET 3,(IX#@)"),
    ("LD C,SET 3,(IX#@)"), ("LD D,SET 3,(IX#@)"), ("LD E,SET 3,(IX#@)"), ("LD H,SET 3,(IX#@)"), ("LD L,SET 3,(IX#@)"), ("SET 3,(IX#@)"), ("LD A,SET 3,(IX#@)"),
    ("LD B,SET 4,(IX#@)"), ("LD C,SET 4,(IX#@)"), ("LD D,SET 4,(IX#@)"), ("LD E,SET 4,(IX#@)"), ("LD H,SET 4,(IX#@)"), ("LD L,SET 4,(IX#@)"), ("SET 4,(IX#@)"),
    ("LD A,SET 4,(IX#@)"), ("LD B,SET 5,(IX#@)"), ("LD C,SET 5,(IX#@)"), ("LD D,SET 5,(IX#@)"), ("LD E,SET 5,(IX#@)"), ("LD H,SET 5,(IX#@)"), ("LD L,SET 5,(IX#@)"),
    ("SET 5,(IX#@)"), ("LD A,SET 5,(IX#@)"), ("LD B,SET 6,(IX#@)"), ("LD C,SET 6,(IX#@)"), ("LD D,SET 6,(IX#@)"), ("LD E,SET 6,(IX#@)"), ("LD H,SET 6,(IX#@)"),
    ("LD L,SET 6,(IX#@)"), ("SET 6,(IX#@)"), ("LD A,SET 6,(IX#@)"), ("LD B,SET 7,(IX#@)"), ("LD C,SET 7,(IX#@)"), ("LD D,SET 7,(IX#@)"), ("LD E,SET 7,(IX#@)"),
    ("LD H,SET 7,(IX#@)"), ("LD L,SET 7,(IX#@)"), ("SET 7,(IX#@)"), ("LD A,SET 7,(IX#@)")
};

const Debugger::mnemonic_code_t Debugger::mnemonicsFD = {
    ("NOP"), ("LD BC,#&"), ("LD (BC),A"), ("INC BC"), ("INC B"), ("DEC B"), ("LD B,#*"),
    ("RLCA"), ("EX AF,AF'"), ("ADD IY,BC"), ("LD A,(BC)"), ("DEC BC"), ("INC C"), ("DEC C"),
    ("LD C,#*"), ("RRCA"), ("DJNZ #@"), ("LD DE,#&"), ("LD (DE),A"), ("INC DE"), ("INC D"),
    ("DEC D"), ("LD D,#*"), ("RLA"), ("JR #@"), ("ADD IY,DE"), ("LD A,(DE)"), ("DEC DE"),
    ("INC E"), ("DEC E"), ("LD E,#*"), ("RRA"), ("JR NZ,#@"), ("LD IY,#&"), ("LD (#&),IY"),
    ("INC IY"), ("INC YH"), ("DEC YH"), ("LD YH,#*"), ("DAA"), ("JR Z,#@"), ("ADD IY,IY"),
    ("LD IY,(#&)"), ("DEC IY"), ("INC YL"), ("DEC YL"), ("LD YL,#*"), ("CPL"), ("JR NC,#@"),
    ("LD SP,#&"), ("LD (#&),A"), ("INC SP"), ("INC (IY#@)"), ("DEC (IY#@)"), ("LD (IY#@),#*"), ("SCF"),
    ("JR C,#@"), ("ADD IY,SP"), ("LD A,(#&)"), ("DEC SP"), ("INC A"), ("DEC A"), ("LD A,#*"),
    ("CCF"), ("LD B,B"), ("LD B,C"), ("LD B,D"), ("LD B,E"), ("LD B,YH"), ("LD B,YL"),
    ("LD B,(IY#@)"), ("LD B,A"), ("LD C,B"), ("LD C,C"), ("LD C,D"), ("LD C,E"), ("LD C,YH"),
    ("LD C,YL"), ("LD C,(IY#@)"), ("LD C,A"), ("LD D,B"), ("LD D,C"), ("LD D,D"), ("LD D,E"),
    ("LD D,YH"), ("LD D,YL"), ("LD D,(IY#@)"), ("LD D,A"), ("LD E,B"), ("LD E,C"), ("LD E,D"),
    ("LD E,E"), ("LD E,YH"), ("LD E,YL"), ("LD E,(IY#@)"), ("LD E,A"), ("LD YH,B"), ("LD YH,C"),
    ("LD YH,D"), ("LD YH,E"), ("LD YH,YH"), ("LD YH,YL"), ("LD H,(IY#@)"), ("LD YH,A"), ("LD YL,B"),
    ("LD YL,C"), ("LD YL,D"), ("LD YL,E"), ("LD YL,YH"), ("LD YL,YL"), ("LD L,(IY#@)"), ("LD YL,A"),
    ("LD (IY#@),B"), ("LD (IY#@),C"), ("LD (IY#@),D"), ("LD (IY#@),E"), ("LD (IY#@),H"), ("LD (IY#@),L"), ("HALT"),
    ("LD (IY#@),A"), ("LD A,B"), ("LD A,C"), ("LD A,D"), ("LD A,E"), ("LD A,YH"), ("LD A,YL"),
    ("LD A,(IY#@)"), ("LD A,A"), ("ADD B"), ("ADD C"), ("ADD D"), ("ADD E"), ("ADD YH"),
    ("ADD YL"), ("ADD (IY#@)"), ("ADD A"), ("ADC B"), ("ADC C"), ("ADC D"), ("ADC E"),
    ("ADC YH"), ("ADC YL"), ("ADC (IY#@)"), ("ADC A"), ("SUB B"), ("SUB C"), ("SUB D"),
    ("SUB E"), ("SUB YH"), ("SUB YL"), ("SUB (IY#@)"), ("SUB A"), ("SBC B"), ("SBC C"),
    ("SBC D"), ("SBC E"), ("SBC YH"), ("SBC YL"), ("SBC (IY#@)"), ("SBC A"), ("AND B"),
    ("AND C"), ("AND D"), ("AND E"), ("AND YH"), ("AND YL"), ("AND (IY#@)"), ("AND A"),
    ("XOR B"), ("XOR C"), ("XOR D"), ("XOR E"), ("XOR YH"), ("XOR YL"), ("XOR (IY#@)"),
    ("XOR A"), ("OR B"), ("OR C"), ("OR D"), ("OR E"), ("OR YH"), ("OR YL"),
    ("OR (IY#@)"), ("OR A"), ("CP B"), ("CP C"), ("CP D"), ("CP E"), ("CP YH"),
    ("CP YL"), ("CP (IY#@)"), ("CP A"), ("RET NZ"), ("POP BC"), ("JP NZ,#&"), ("JP #&"),
    ("CALL NZ,#&"), ("PUSH BC"), ("ADD #*"), ("RST &00"), ("RET Z"), ("RET"), ("JP Z,#&"),
    ("???"), ("CALL Z,#&"), ("CALL #&"), ("ADC #*"), ("RST &08"), ("RET NC"), ("POP DE"),
    ("JP NC,#&"), ("OUT (#*),A"), ("CALL NC,#&"), ("PUSH DE"), ("SUB #*"), ("RST &10"), ("RET C"),
    ("EXX"), ("JP C,#&"), ("IN A,(#*)"), ("CALL C,#&"), ("???"), ("SBC #*"), ("RST &18"),
    ("RET PO"), ("POP IY"), ("JP PO,#&"), ("EX (SP),IY"), ("CALL PO,#&"), ("PUSH IY"), ("AND #*"),
    ("RST &20"), ("RET PE"), ("LD PC,IY"), ("JP PE,#&"), ("EX DE,IY"), ("CALL PE,#&"), ("???"),
    ("XOR #*"), ("RST &28"), ("RET P"), ("POP AF"), ("JP P,#&"), ("DI"), ("CALL P,#&"),
    ("PUSH AF"), ("OR #*"), ("RST &30"), ("RET M"), ("LD SP,IY"), ("JP M,#&"), ("EI"),
    ("CALL M,#&"), ("???"), ("CP #*"), ("RST &38")
};

const Debugger::mnemonic_code_t Debugger::mnemonicsFDCB = {
    ("RLC (IY#@)->B"), ("RLC (IY#@)->C"), ("RLC (IY#@)->D"), ("RLC (IY#@)->E"), ("RLC (IY#@)->H"), ("RLC (IY#@)->L"), ("RLC (IY#@)"),
    ("RLC (IY#@)->A"), ("RRC (IY#@)->B"), ("RRC (IY#@)->C"), ("RRC (IY#@)->D"), ("RRC (IY#@)->E"), ("RRC (IY#@)->H"), ("RRC (IY#@)->L"),
    ("RRC (IY#@)"), ("RRC (IY#@)->A"), ("RL (IY#@)->B"), ("RL (IY#@)->C"), ("RL (IY#@)->D"), ("RL (IY#@)->E"), ("RL (IY#@)->H"),
    ("RL (IY#@)->L"), ("RL (IY#@)"), ("RL (IY#@)->A"), ("RR (IY#@)->B"), ("RR (IY#@)->C"), ("RR (IY#@)->D"), ("RR (IY#@)->E"),
    ("RR (IY#@)->H"), ("RR (IY#@)->L"), ("RR (IY#@)"), ("RR (IY#@)->A"), ("SLA (IY#@)->B"), ("SLA (IY#@)->C"), ("SLA (IY#@)->D"),
    ("SLA (IY#@)->E"), ("SLA (IY#@)->H"), ("SLA (IY#@)->L"), ("SLA (IY#@)"), ("SLA (IY#@)->A"), ("SRA (IY#@)->B"), ("SRA (IY#@)->C"),
    ("SRA (IY#@)->D"), ("SRA (IY#@)->E"), ("SRA (IY#@)->H"), ("SRA (IY#@)->L"), ("SRA (IY#@)"), ("SRA (IY#@)->A"), ("SLL (IY#@)->B"),
    ("SLL (IY#@)->C"), ("SLL (IY#@)->D"), ("SLL (IY#@)->E"), ("SLL (IY#@)->H"), ("SLL (IY#@)->L"), ("SLL (IY#@)"), ("SLL (IY#@)->A"),
    ("SRL (IY#@)->B"), ("SRL (IY#@)->C"), ("SRL (IY#@)->D"), ("SRL (IY#@)->E"), ("SRL (IY#@)->H"), ("SRL (IY#@)->L"), ("SRL (IY#@)"),
    ("SRL (IY#@)->A"), ("???"), ("???"), ("???"), ("???"), ("???"), ("???"),
    ("BIT 0,(IY#@)"), ("???"), ("???"), ("???"), ("???"), ("???"), ("???"),
    ("???"), ("BIT 1,(IY#@)"), ("???"), ("???"), ("???"), ("???"), ("???"),
    ("???"), ("???"), ("BIT 2,(IY#@)"), ("???"), ("???"), ("???"), ("???"),
    ("???"), ("???"), ("???"), ("BIT 3,(IY#@)"), ("???"), ("???"), ("???"),
    ("???"), ("???"), ("???"), ("???"), ("BIT 4,(IY#@)"), ("???"), ("???"),
    ("???"), ("???"), ("???"), ("???"), ("???"), ("BIT 5,(IY#@)"), ("???"),
    ("???"), ("???"), ("???"), ("???"), ("???"), ("???"), ("BIT 6,(IY#@)"),
    ("???"), ("???"), ("???"), ("???"), ("???"), ("???"), ("???"),
    ("BIT 7,(IY#@)"), ("???"), ("RES 0,(IY#@)->B"), ("RES 0,(IY#@)->C"), ("RES 0,(IY#@)->D"), ("RES 0,(IY#@)->E"), ("RES 0,(IY#@)->H"),
    ("RES 0,(IY#@)->L"), ("RES 0,(IY#@)"), ("RES 0,(IY#@)->A"), ("RES 1,(IY#@)->B"), ("RES 1,(IY#@)->C"), ("RES 1,(IY#@)->D"), ("RES 1,(IY#@)->E"),
    ("RES 1,(IY#@)->H"), ("RES 1,(IY#@)->L"), ("RES 1,(IY#@)"), ("RES 1,(IY#@)->A"), ("RES 2,(IY#@)->B"), ("RES 2,(IY#@)->C"), ("RES 2,(IY#@)->D"),
    ("RES 2,(IY#@)->E"), ("RES 2,(IY#@)->H"), ("RES 2,(IY#@)->L"), ("RES 2,(IY#@)"), ("RES 2,(IY#@)->A"), ("RES 3,(IY#@)->B"), ("RES 3,(IY#@)->C"),
    ("RES 3,(IY#@)->D"), ("RES 3,(IY#@)->E"), ("RES 3,(IY#@)->H"), ("RES 3,(IY#@)->L"), ("RES 3,(IY#@)"), ("RES 3,(IY#@)->A"), ("RES 4,(IY#@)->B"),
    ("RES 4,(IY#@)->C"), ("RES 4,(IY#@)->D"), ("RES 4,(IY#@)->E"), ("RES 4,(IY#@)->H"), ("RES 4,(IY#@)->L"), ("RES 4,(IY#@)"), ("RES 4,(IY#@)->A"),
    ("RES 5,(IY#@)->B"), ("RES 5,(IY#@)->C"), ("RES 5,(IY#@)->D"), ("RES 5,(IY#@)->E"), ("RES 5,(IY#@)->H"), ("RES 5,(IY#@)->L"), ("RES 5,(IY#@)"),
    ("RES 5,(IY#@)->A"), ("RES 6,(IY#@)->B"), ("RES 6,(IY#@)->C"), ("RES 6,(IY#@)->D"), ("RES 6,(IY#@)->E"), ("RES 6,(IY#@)->H"), ("RES 6,(IY#@)->L"),
    ("RES 6,(IY#@)"), ("RES 6,(IY#@)->A"), ("RES 7,(IY#@)->B"), ("RES 7,(IY#@)->C"), ("RES 7,(IY#@)->D"), ("RES 7,(IY#@)->E"), ("RES 7,(IY#@)->H"),
    ("RES 7,(IY#@)->L"), ("RES 7,(IY#@)"), ("RES 7,(IY#@)->A"), ("SET 0,(IY#@)->B"), ("SET 0,(IY#@)->C"), ("SET 0,(IY#@)->D"), ("SET 0,(IY#@)->E"),
    ("SET 0,(IY#@)->H"), ("SET 0,(IY#@)->L"), ("SET 0,(IY#@)"), ("SET 0,(IY#@)->A"), ("SET 1,(IY#@)->B"), ("SET 1,(IY#@)->C"), ("SET 1,(IY#@)->D"),
    ("SET 1,(IY#@)->E"), ("SET 1,(IY#@)->H"), ("SET 1,(IY#@)->L"), ("SET 1,(IY#@)"), ("SET 1,(IY#@)->A"), ("SET 2,(IY#@)->B"), ("SET 2,(IY#@)->C"),
    ("SET 2,(IY#@)->D"), ("SET 2,(IY#@)->E"), ("SET 2,(IY#@)->H"), ("SET 2,(IY#@)->L"), ("SET 2,(IY#@)"), ("SET 2,(IY#@)->A"), ("SET 3,(IY#@)->B"),
    ("SET 3,(IY#@)->C"), ("SET 3,(IY#@)->D"), ("SET 3,(IY#@)->E"), ("SET 3,(IY#@)->H"), ("SET 3,(IY#@)->L"), ("SET 3,(IY#@)"), ("SET 3,(IY#@)->A"),
    ("SET 4,(IY#@)->B"), ("SET 4,(IY#@)->C"), ("SET 4,(IY#@)->D"), ("SET 4,(IY#@)->E"), ("SET 4,(IY#@)->H"), ("SET 4,(IY#@)->L"), ("SET 4,(IY#@)"),
    ("SET 4,(IY#@)->A"), ("SET 5,(IY#@)->B"), ("SET 5,(IY#@)->C"), ("SET 5,(IY#@)->D"), ("SET 5,(IY#@)->E"), ("SET 5,(IY#@)->H"), ("SET 5,(IY#@)->L"),
    ("SET 5,(IY#@)"), ("SET 5,(IY#@)->A"), ("SET 6,(IY#@)->B"), ("SET 6,(IY#@)->C"), ("SET 6,(IY#@)->D"), ("SET 6,(IY#@)->E"), ("SET 6,(IY#@)->H"),
    ("SET 6,(IY#@)->L"), ("SET 6,(IY#@)"), ("SET 6,(IY#@)->A"), ("SET 7,(IY#@)->B"), ("SET 7,(IY#@)->C"), ("SET 7,(IY#@)->D"), ("SET 7,(IY#@)->E"),
    ("SET 7,(IY#@)->H"), ("SET 7,(IY#@)->L"), ("SET 7,(IY#@)"), ("SET 7,(IY#@)->A")
};

const Debugger::mnemonic_code_t Debugger::mnemonicsFDCB_ = {
    ("LD B,RLC (IY#@)"), ("LD C,RLC (IY#@)"), ("LD D,RLC (IY#@)"), ("LD E,RLC (IY#@)"), ("LD H,RLC (IY#@)"), ("LD L,RLC (IY#@)"), ("RLC (IY#@)"),
    ("LD A,RLC (IY#@)"), ("LD B,RRC (IY#@)"), ("LD C,RRC (IY#@)"), ("LD D,RRC (IY#@)"), ("LD E,RRC (IY#@)"), ("LD H,RRC (IY#@)"), ("LD L,RRC (IY#@)"),
    ("RRC (IY#@)"), ("LD A,RRC (IY#@)"), ("LD B,RL (IY#@)"), ("LD C,RL (IY#@)"), ("LD D,RL (IY#@)"), ("LD E,RL (IY#@)"), ("LD H,RL (IY#@)"),
    ("LD L,RL (IY#@)"), ("RL (IY#@)"), ("LD A,RL (IY#@)"), ("LD B,RR (IY#@)"), ("LD C,RR (IY#@)"), ("LD D,RR (IY#@)"), ("LD E,RR (IY#@)"),
    ("LD H,RR (IY#@)"), ("LD L,RR (IY#@)"), ("RR (IY#@)"), ("LD A,RR (IY#@)"), ("LD B,SLA (IY#@)"), ("LD C,SLA (IY#@)"), ("LD D,SLA (IY#@)"),
    ("LD E,SLA (IY#@)"), ("LD H,SLA (IY#@)"), ("LD L,SLA (IY#@)"), ("SLA (IY#@)"), ("LD A,SLA (IY#@)"), ("LD B,SRA (IY#@)"), ("LD C,SRA (IY#@)"),
    ("LD D,SRA (IY#@)"), ("LD E,SRA (IY#@)"), ("LD H,SRA (IY#@)"), ("LD L,SRA (IY#@)"), ("SRA (IY#@)"), ("LD A,SRA (IY#@)"), ("LD B,SLL (IY#@)"),
    ("LD C,SLL (IY#@)"), ("LD D,SLL (IY#@)"), ("LD E,SLL (IY#@)"), ("LD H,SLL (IY#@)"), ("LD L,SLL (IY#@)"), ("SLL (IY#@)"), ("LD A,SLL (IY#@)"),
    ("LD B,SRL (IY#@)"), ("LD C,SRL (IY#@)"), ("LD D,SRL (IY#@)"), ("LD E,SRL (IY#@)"), ("LD H,SRL (IY#@)"), ("LD L,SRL (IY#@)"), ("SRL (IY#@)"),
    ("LD A,SRL (IY#@)"), ("BIT 0,(IY#@)"), ("BIT 0,(IY#@)"), ("BIT 0,(IY#@)"), ("BIT 0,(IY#@)"), ("BIT 0,(IY#@)"), ("BIT 0,(IY#@)"),
    ("BIT 0,(IY#@)"), ("BIT 0,(IY#@)"), ("BIT 1,(IY#@)"), ("BIT 1,(IY#@)"), ("BIT 1,(IY#@)"), ("BIT 1,(IY#@)"), ("BIT 1,(IY#@)"),
    ("BIT 1,(IY#@)"), ("BIT 1,(IY#@)"), ("BIT 1,(IY#@)"), ("BIT 2,(IY#@)"), ("BIT 2,(IY#@)"), ("BIT 2,(IY#@)"), ("BIT 2,(IY#@)"),
    ("BIT 2,(IY#@)"), ("BIT 2,(IY#@)"), ("BIT 2,(IY#@)"), ("BIT 2,(IY#@)"), ("BIT 3,(IY#@)"), ("BIT 3,(IY#@)"), ("BIT 3,(IY#@)"),
    ("BIT 3,(IY#@)"), ("BIT 3,(IY#@)"), ("BIT 3,(IY#@)"), ("BIT 3,(IY#@)"), ("BIT 3,(IY#@)"), ("BIT 4,(IY#@)"), ("BIT 4,(IY#@)"),
    ("BIT 4,(IY#@)"), ("BIT 4,(IY#@)"), ("BIT 4,(IY#@)"), ("BIT 4,(IY#@)"), ("BIT 4,(IY#@)"), ("BIT 4,(IY#@)"), ("BIT 5,(IY#@)"),
    ("BIT 5,(IY#@)"), ("BIT 5,(IY#@)"), ("BIT 5,(IY#@)"), ("BIT 5,(IY#@)"), ("BIT 5,(IY#@)"), ("BIT 5,(IY#@)"), ("BIT 5,(IY#@)"),
    ("BIT 6,(IY#@)"), ("BIT 6,(IY#@)"), ("BIT 6,(IY#@)"), ("BIT 6,(IY#@)"), ("BIT 6,(IY#@)"), ("BIT 6,(IY#@)"), ("BIT 6,(IY#@)"),
    ("BIT 6,(IY#@)"), ("BIT 7,(IY#@)"), ("BIT 7,(IY#@)"), ("BIT 7,(IY#@)"), ("BIT 7,(IY#@)"), ("BIT 7,(IY#@)"), ("BIT 7,(IY#@)"),
    ("BIT 7,(IY#@)"), ("BIT 7,(IY#@)"), ("LD B,RES 0,(IY#@)"), ("LD C,RES 0,(IY#@)"), ("LD D,RES 0,(IY#@)"), ("LD E,RES 0,(IY#@)"), ("LD H,RES 0,(IY#@)"),
    ("LD L,RES 0,(IY#@)"), ("RES 0,(IY#@)"), ("LD A,RES 0,(IY#@)"), ("LD B,RES 1,(IY#@)"), ("LD C,RES 1,(IY#@)"), ("LD D,RES 1,(IY#@)"), ("LD E,RES 1,(IY#@)"),
    ("LD H,RES 1,(IY#@)"), ("LD L,RES 1,(IY#@)"), ("RES 1,(IY#@)"), ("LD A,RES 1,(IY#@)"), ("LD B,RES 2,(IY#@)"), ("LD C,RES 2,(IY#@)"), ("LD D,RES 2,(IY#@)"),
    ("LD E,RES 2,(IY#@)"), ("LD H,RES 2,(IY#@)"), ("LD L,RES 2,(IY#@)"), ("RES 2,(IY#@)"), ("LD A,RES 2,(IY#@)"), ("LD B,RES 3,(IY#@)"), ("LD C,RES 3,(IY#@)"),
    ("LD D,RES 3,(IY#@)"), ("LD E,RES 3,(IY#@)"), ("LD H,RES 3,(IY#@)"), ("LD L,RES 3,(IY#@)"), ("RES 3,(IY#@)"), ("LD A,RES 3,(IY#@)"), ("LD B,RES 4,(IY#@)"),
    ("LD C,RES 4,(IY#@)"), ("LD D,RES 4,(IY#@)"), ("LD E,RES 4,(IY#@)"), ("LD H,RES 4,(IY#@)"), ("LD L,RES 4,(IY#@)"), ("RES 4,(IY#@)"), ("LD A,RES 4,(IY#@)"),
    ("LD B,RES 5,(IY#@)"), ("LD C,RES 5,(IY#@)"), ("LD D,RES 5,(IY#@)"), ("LD E,RES 5,(IY#@)"), ("LD H,RES 5,(IY#@)"), ("LD L,RES 5,(IY#@)"), ("RES 5,(IY#@)"),
    ("LD A,RES 5,(IY#@)"), ("LD B,RES 6,(IY#@)"), ("LD C,RES 6,(IY#@)"), ("LD D,RES 6,(IY#@)"), ("LD E,RES 6,(IY#@)"), ("LD H,RES 6,(IY#@)"), ("LD L,RES 6,(IY#@)"),
    ("RES 6,(IY#@)"), ("LD A,RES 6,(IY#@)"), ("LD B,RES 7,(IY#@)"), ("LD C,RES 7,(IY#@)"), ("LD D,RES 7,(IY#@)"), ("LD E,RES 7,(IY#@)"), ("LD H,RES 7,(IY#@)"),
    ("LD L,RES 7,(IY#@)"), ("RES 7,(IY#@)"), ("LD A,RES 7,(IY#@)"), ("LD B,SET 0,(IY#@)"), ("LD C,SET 0,(IY#@)"), ("LD D,SET 0,(IY#@)"), ("LD E,SET 0,(IY#@)"),
    ("LD H,SET 0,(IY#@)"), ("LD L,SET 0,(IY#@)"), ("SET 0,(IY#@)"), ("LD A,SET 0,(IY#@)"), ("LD B,SET 1,(IY#@)"), ("LD C,SET 1,(IY#@)"), ("LD D,SET 1,(IY#@)"),
    ("LD E,SET 1,(IY#@)"), ("LD H,SET 1,(IY#@)"), ("LD L,SET 1,(IY#@)"), ("SET 1,(IY#@)"), ("LD A,SET 1,(IY#@)"), ("LD B,SET 2,(IY#@)"), ("LD C,SET 2,(IY#@)"),
    ("LD D,SET 2,(IY#@)"), ("LD E,SET 2,(IY#@)"), ("LD H,SET 2,(IY#@)"), ("LD L,SET 2,(IY#@)"), ("SET 2,(IY#@)"), ("LD A,SET 2,(IY#@)"), ("LD B,SET 3,(IY#@)"),
    ("LD C,SET 3,(IY#@)"), ("LD D,SET 3,(IY#@)"), ("LD E,SET 3,(IY#@)"), ("LD H,SET 3,(IY#@)"), ("LD L,SET 3,(IY#@)"), ("SET 3,(IY#@)"), ("LD A,SET 3,(IY#@)"),
    ("LD B,SET 4,(IY#@)"), ("LD C,SET 4,(IY#@)"), ("LD D,SET 4,(IY#@)"), ("LD E,SET 4,(IY#@)"), ("LD H,SET 4,(IY#@)"), ("LD L,SET 4,(IY#@)"), ("SET 4,(IY#@)"),
    ("LD A,SET 4,(IY#@)"), ("LD B,SET 5,(IY#@)"), ("LD C,SET 5,(IY#@)"), ("LD D,SET 5,(IY#@)"), ("LD E,SET 5,(IY#@)"), ("LD H,SET 5,(IY#@)"), ("LD L,SET 5,(IY#@)"),
    ("SET 5,(IY#@)"), ("LD A,SET 5,(IY#@)"), ("LD B,SET 6,(IY#@)"), ("LD C,SET 6,(IY#@)"), ("LD D,SET 6,(IY#@)"), ("LD E,SET 6,(IY#@)"), ("LD H,SET 6,(IY#@)"),
    ("LD L,SET 6,(IY#@)"), ("SET 6,(IY#@)"), ("LD A,SET 6,(IY#@)"), ("LD B,SET 7,(IY#@)"), ("LD C,SET 7,(IY#@)"), ("LD D,SET 7,(IY#@)"), ("LD E,SET 7,(IY#@)"),
    ("LD H,SET 7,(IY#@)"), ("LD L,SET 7,(IY#@)"), ("SET 7,(IY#@)"), ("LD A,SET 7,(IY#@)")
};

const Debugger::mnemonic_code_t Debugger::mnemonics8080 = {
    ("NOP"), ("LXI B,#&"), ("STAX B"), ("INX B"), ("INR B"), ("DCR B"), ("MVI B,#*"),
    ("RLC"), ("???"), ("DAD B"), ("LDAX B"), ("DCX B"), ("INR C"), ("DCR C"),
    ("MVI C,#*"), ("RRC"), ("???"), ("LXI D,#&"), ("STAX D"), ("INX D"), ("INR D"),
    ("DCR D"), ("MVI D,#*"), ("RAL"), ("???"), ("DAD D"), ("LDAX D"), ("DCX D"),
    ("INR E"), ("DCR E"), ("MVI E,#*"), ("RAR"), ("???"), ("LXI H,#&"), ("SHLD #&"),
    ("INX H"), ("INR H"), ("DCR H"), ("MVI H,#*"), ("DAA"), ("???"), ("DAD H"),
    ("LHLD #&"), ("DCX H"), ("INR L"), ("DCR L"), ("MVI L,#*"), ("CMA"), ("???"),
    ("LXI SP,#&"), ("STA #&"), ("INX SP"), ("INR M"), ("DCR M"), ("MVI M,#*"), ("STC"),
    ("???"), ("DAD SP"), ("LDA #&"), ("DCX SP"), ("INR A"), ("DCR A"), ("MVI A,#*"),
    ("CMC"), ("MOV B,B"), ("MOV B,C"), ("MOV B,D"), ("MOV B,E"), ("MOV B,H"), ("MOV B,L"),
    ("MOV B,M"), ("MOV B,A"), ("MOV C,B"), ("MOV C,C"), ("MOV C,D"), ("MOV C,E"), ("MOV C,H"),
    ("MOV C,L"), ("MOV C,M"), ("MOV C,A"), ("MOV D,B"), ("MOV D,C"), ("MOV D,D"), ("MOV D,E"),
    ("MOV D,H"), ("MOV D,L"), ("MOV D,M"), ("MOV D,A"), ("MOV E,B"), ("MOV E,C"), ("MOV E,D"),
    ("MOV E,E"), ("MOV E,H"), ("MOV E,L"), ("MOV E,M"), ("MOV E,A"), ("MOV H,B"), ("MOV H,C"),
    ("MOV H,D"), ("MOV H,E"), ("MOV H,H"), ("MOV H,L"), ("MOV H,M"), ("MOV H,A"), ("MOV L,B"),
    ("MOV L,C"), ("MOV L,D"), ("MOV L,E"), ("MOV L,H"), ("MOV L,L"), ("MOV L,M"), ("MOV L,A"),
    ("MOV M,B"), ("MOV M,C"), ("MOV M,D"), ("MOV M,E"), ("MOV M,H"), ("MOV M,L"), ("HLT"),
    ("MOV M,A"), ("MOV A,B"), ("MOV A,C"), ("MOV A,D"), ("MOV A,E"), ("MOV A,H"), ("MOV A,L"),
    ("MOV A,M"), ("MOV A,A"), ("ADD B"), ("ADD C"), ("ADD D"), ("ADD E"), ("ADD H"),
    ("ADD L"), ("ADD M"), ("ADD A"), ("ADC B"), ("ADC C"), ("ADC D"), ("ADC E"),
    ("ADC H"), ("ADC L"), ("ADC M"), ("ADC A"), ("SUB B"), ("SUB C"), ("SUB D"),
    ("SUB E"), ("SUB H"), ("SUB L"), ("SUB M"), ("SUB A"), ("SBB B"), ("SBB C"),
    ("SBB D"), ("SBB E"), ("SBB H"), ("SBB L"), ("SBB M"), ("SBB A"), ("ANA B"),
    ("ANA C"), ("ANA D"), ("ANA E"), ("ANA H"), ("ANA L"), ("ANA M"), ("ANA A"),
    ("XRA B"), ("XRA C"), ("XRA D"), ("XRA E"), ("XRA H"), ("XRA L"), ("XRA M"),
    ("XRA A"), ("ORA B"), ("ORA C"), ("ORA D"), ("ORA E"), ("ORA H"), ("ORA L"),
    ("ORA M"), ("ORA A"), ("CMP B"), ("CMP C"), ("CMP D"), ("CMP E"), ("CMP H"),
    ("CMP L"), ("CMP M"), ("CMP A"), ("RNZ"), ("POP B"), ("JNZ #&"), ("JMP #&"),
    ("CNZ #&"), ("PUSH B"), ("ADI #*"), ("RST 0"), ("RZ"), ("RET"), ("JZ #&"),
    ("???"), ("CZ #&"), ("CALL #&"), ("ACI #*"), ("RST 1"), ("RNC"), ("POP D"),
    ("JNC #&"), ("OUT #*"), ("CNC #&"), ("PUSH D"), ("SUI #*"), ("RST 2"), ("RC"),
    ("???"), ("JC #&"), ("IN #*"), ("CC #&"), ("???"), ("SBI #*"), ("RST 3"),
    ("RPO"), ("POP H"), ("JPO #&"), ("XTHL"), ("CPO #&"), ("PUSH H"), ("ANI #*"),
    ("RST 4"), ("RPE"), ("PCHL"), ("JPE #&"), ("XCHG"), ("CPE #&"), ("???"),
    ("XRI #*"), ("RST 5"), ("RP"), ("POP PSW"), ("JP #&"), ("DI"), ("CP #&"),
    ("PUSH PSW"), ("ORI #*"), ("RST 6"), ("RM"), ("SPHL"), ("JM #&"), ("EI"),
    ("CM #&"), ("???"), ("CPI #*"), ("RST 7")
};

Debugger::Debugger(Memory& memory)
    : memory(memory), _internal_debug(0), _jpjr(0), _ret(0), stepover_address(0),
      stepover(0), stepout(0), bp_break_at_pc(0), bp_stepover_sp(0),
      temp_addr(0), disassembly_settings() { }

char Debugger::make_byte_char(byte value) {
    if ((value < 32) || (value > 126)) {
        return '.';
    }

    return value;
}

void Debugger::toggle_breakpoint(word address) {
    const word page = get_debug_page(address);
    const word offset = address & Memory::BankAddressMask;
    memory.set_breakpoint(page, offset, !memory.has_breakpoint(page, offset));
}

byte Debugger::read_debug_byte(word address) {
    return get_byte_debug(address);
}

word Debugger::read_debug_word(word address) {
    return static_cast<word>(get_byte_debug(address) |
                             (get_byte_debug(static_cast<word>(address + 1)) << 8));
}

void Debugger::write_debug_byte(word address, byte value) {
    memory.banks[get_debug_page(address)][address & Memory::BankAddressMask].data = value;
}

std::optional<word> Debugger::find_debug_bytes(
    const std::vector<byte>& pattern, word after_address) {
    if (pattern.empty() || pattern.size() > 0x10000u) {
        return std::nullopt;
    }

    word address = static_cast<word>(after_address + 1);
    for (size_t candidate = 0; candidate < 0x10000u; ++candidate) {
        bool matches = true;
        for (size_t offset = 0; offset < pattern.size(); ++offset) {
            if (read_debug_byte(static_cast<word>(address + offset)) !=
                pattern[offset]) {
                matches = false;
                break;
            }
        }
        if (matches) return address;
        ++address;
    }
    return std::nullopt;
}

std::vector<byte> Debugger::read_debug_bytes(word from, word to) {
    if (to < from) {
        throw MemoryException("The final address precedes the start address.");
    }
    std::vector<byte> data(static_cast<size_t>(to - from) + 1);
    for (size_t offset = 0; offset < data.size(); ++offset) {
        data[offset] = read_debug_byte(static_cast<word>(from + offset));
    }
    return data;
}

void Debugger::write_debug_bytes(word address, const std::vector<byte>& data) {
    if (data.empty()) {
        throw MemoryException("The binary file is empty.");
    }
    if (data.size() > 0x10000u - static_cast<size_t>(address)) {
        throw MemoryException("The binary file does not fit before address FFFF.");
    }
    for (size_t offset = 0; offset < data.size(); ++offset) {
        write_debug_byte(static_cast<word>(address + offset), data[offset]);
    }
}

std::optional<std::vector<byte>> Debugger::assemble_instruction(
    word address, const std::string& instruction,
    std::string& error_message) const {
    error_message.clear();
    const std::string input = canonical_mnemonic(instruction);
    if (input.empty()) {
        error_message = "Enter an instruction.";
        return std::nullopt;
    }

    if (input == "DB" || input.rfind("DB ", 0) == 0 ||
        input == "DEFB" || input.rfind("DEFB ", 0) == 0) {
        const std::optional<byte> value = parse_data_byte(input);
        if (!value) {
            error_message = "DB requires one byte value from 0 to 255.";
            return std::nullopt;
        }
        return std::vector<byte>{*value};
    }

    if (input == "RST" || input.rfind("RST ", 0) == 0) {
        const std::optional<byte> opcode = parse_rst_opcode(input);
        if (!opcode) {
            error_message = "RST requires a vector from 0 to 7 or 0 to 56 in steps of 8.";
            return std::nullopt;
        }
        return std::vector<byte>{*opcode};
    }

    const std::vector<std::string> candidates = mnemonic_candidates(
        input, disassembly_settings.platform);
    bool matched = false;

    const auto search_table =
        [&](const mnemonic_code_t& table,
            std::initializer_list<byte> prefix,
            bool indexed_cb) -> std::optional<std::vector<byte>> {
        for (int opcode = 0; opcode < 256; ++opcode) {
            std::vector<AssemblyOperand> operands;
            bool entry_matches = false;
            for (const std::string& candidate : candidates) {
                if (match_mnemonic(candidate, table[opcode], operands)) {
                    entry_matches = true;
                    break;
                }
            }
            if (!entry_matches) continue;
            matched = true;

            size_t instruction_length = prefix.size() + 1;
            for (const AssemblyOperand& operand : operands) {
                instruction_length += operand.kind == '&' ? 2 : 1;
            }

            std::vector<byte> encoded_operands;
            for (const AssemblyOperand& operand : operands) {
                switch (operand.kind) {
                    case '&':
                        if (operand.value < 0 || operand.value > 0xffff) {
                            error_message = "The 16-bit operand is out of range.";
                            return std::nullopt;
                        }
                        encoded_operands.push_back(
                            static_cast<byte>(operand.value & 0xff));
                        encoded_operands.push_back(
                            static_cast<byte>((operand.value >> 8) & 0xff));
                        break;

                    case '*':
                        if (operand.value < 0 || operand.value > 0xff) {
                            error_message = "The 8-bit operand is out of range.";
                            return std::nullopt;
                        }
                        encoded_operands.push_back(
                            static_cast<byte>(operand.value));
                        break;

                    case '@':
                        if (operand.index_displacement) {
                            if (operand.value < -128 || operand.value > 127) {
                                error_message =
                                    "The index displacement is out of range.";
                                return std::nullopt;
                            }
                            encoded_operands.push_back(
                                static_cast<byte>(operand.value & 0xff));
                        } else {
                            if (operand.value < 0 || operand.value > 0xffff) {
                                error_message =
                                    "The relative jump target is out of range.";
                                return std::nullopt;
                            }
                            const unsigned int next_address =
                                (static_cast<unsigned int>(address) +
                                 instruction_length) & 0xffffu;
                            const unsigned int delta =
                                (static_cast<unsigned int>(operand.value) -
                                 next_address) & 0xffffu;
                            const int displacement = delta <= 0x7fffu
                                ? static_cast<int>(delta)
                                : static_cast<int>(delta) - 0x10000;
                            if (displacement < -128 || displacement > 127) {
                                error_message =
                                    "The relative jump target is too far away.";
                                return std::nullopt;
                            }
                            encoded_operands.push_back(
                                static_cast<byte>(displacement & 0xff));
                        }
                        break;
                }
            }

            std::vector<byte> result(prefix.begin(), prefix.end());
            if (indexed_cb) {
                if (encoded_operands.size() != 1) {
                    error_message = "Invalid indexed CB instruction.";
                    return std::nullopt;
                }
                result.push_back(encoded_operands.front());
                result.push_back(static_cast<byte>(opcode));
            } else {
                result.push_back(static_cast<byte>(opcode));
                result.insert(result.end(), encoded_operands.begin(),
                              encoded_operands.end());
            }
            return result;
        }
        return std::nullopt;
    };

    const auto try_table =
        [&](const mnemonic_code_t& table,
            std::initializer_list<byte> prefix,
            bool indexed_cb = false) -> std::optional<std::vector<byte>> {
        const auto result = search_table(table, prefix, indexed_cb);
        return result;
    };

    if (disassembly_settings.platform ==
        DebuggerDisassemblyPlatform::ZilogZ80) {
        if (auto result = try_table(mnemonicsZ80, {})) return result;
        if (matched) return std::nullopt;
        if (auto result = try_table(mnemonicsCB, {0xcb})) return result;
        if (matched) return std::nullopt;
        if (auto result = try_table(mnemonicsED, {0xed})) return result;
        if (matched) return std::nullopt;
        if (auto result = try_table(mnemonicsDD, {0xdd})) return result;
        if (matched) return std::nullopt;
        if (auto result = try_table(mnemonicsFD, {0xfd})) return result;
        if (matched) return std::nullopt;
        if (auto result = try_table(mnemonicsDDCB, {0xdd, 0xcb}, true)) {
            return result;
        }
        if (matched) return std::nullopt;
        if (auto result = try_table(mnemonicsFDCB, {0xfd, 0xcb}, true)) {
            return result;
        }
        if (matched) return std::nullopt;
        if (auto result = try_table(mnemonicsDDCB_, {0xdd, 0xcb}, true)) {
            return result;
        }
        if (matched) return std::nullopt;
        if (auto result = try_table(mnemonicsFDCB_, {0xfd, 0xcb}, true)) {
            return result;
        }
    } else {
        if (auto result = try_table(mnemonics8080, {})) return result;
    }

    if (error_message.empty()) {
        error_message = "Unknown instruction or invalid operand.";
    }
    return std::nullopt;
}

const DebuggerDisassemblySettings& Debugger::get_disassembly_settings() const {
    return disassembly_settings;
}

void Debugger::set_disassembly_settings(
    const DebuggerDisassemblySettings& settings) {
    disassembly_settings = settings;
}

const DebuggerMemoryViewState& Debugger::get_memory_view_state() const {
    return memory_view_state;
}

void Debugger::set_memory_view_state(const DebuggerMemoryViewState& state) {
    memory_view_state = state;
    for (byte& page : memory_view_state.pages) {
        if (page > 31) page = 31;
    }
    if (memory_view_state.expansion_rom > 15) {
        memory_view_state.expansion_rom = 15;
    }
}

#define fill_byte() { \
    sprintf(hexcode_ptr, "%02X ", dbyte); \
    hexcode_ptr += 3; \
    *remark_ptr++ = make_byte_char(dbyte); \
}

#define fetch_fill_byte() { \
    dbyte = fetch_byte(out_data->next_address++); \
    fill_byte(); \
}

#define fetch_fill_byte2() { \
    dbyte2 = fetch_byte(out_data->next_address++); \
    sprintf(hexcode_ptr, "%02X ", dbyte2); \
    hexcode_ptr += 3; \
    *remark_ptr++ = make_byte_char(dbyte2); \
}

void Debugger::disassemble(word in_address, Debugger::disassembly_t *out_data) {
    disassemble(in_address, out_data, false);
}

void Debugger::disassemble(word in_address, Debugger::disassembly_t *out_data, bool cpu_fetch) {
    static const int LenWorkingArea = 40;
    const auto fetch_byte = [this, cpu_fetch](word address) {
        const word bank = cpu_fetch ? memory.page_read[address >> 14] : get_debug_page(address);
        return memory.banks[bank][address & Memory::BankAddressMask].data;
    };

    int defb, offset_first;
    char *hexcode_ptr, *remark_ptr;
    char *str_src, *str_dest, *find_ptr;
    char working_area[LenWorkingArea];
    char working_area2[LenWorkingArea];
    byte dbyte, dbyte2, offset, first_byte;

    // clear out data area
    memset(working_area, 0, LenWorkingArea);
    memset(out_data, 0, sizeof(disassembly_t));
    out_data->next_address = in_address;

    // init
    hexcode_ptr = out_data->str_out_hexcode;
    remark_ptr = out_data->str_out_remark;
    defb = 0;
    offset_first = 0;
    offset = 0;

    // print address
    sprintf(out_data->str_out_address, "%04X", out_data->next_address);

    // fetch first byte
    fetch_fill_byte();
    first_byte = dbyte;

    // pick opcode
    if (disassembly_settings.platform ==
        DebuggerDisassemblyPlatform::ZilogZ80) {
        switch (dbyte) {
            case 0xCB:
                fetch_fill_byte();
                memcpy(working_area, mnemonicsCB[dbyte], DisassemblyOpLen);
                break;
            case 0xED:
                fetch_fill_byte();
                memcpy(working_area, mnemonicsED[dbyte], DisassemblyOpLen);
                break;
            case 0xDD:
            case 0xFD: {
                const bool use_iy = dbyte == 0xFD;
                const auto& indexed = use_iy ? mnemonicsFD : mnemonicsDD;
                const auto& indexed_bits = use_iy ? mnemonicsFDCB : mnemonicsDDCB;
                const auto& undocumented_bits = use_iy ? mnemonicsFDCB_ : mnemonicsDDCB_;
                fetch_fill_byte();
                if (dbyte == 0xCB) {
                    fetch_fill_byte();
                    offset_first = 1;
                    offset = dbyte;
                    fetch_fill_byte();
                    const auto& mnemonic = indexed_bits[dbyte][0] == '?'
                        ? undocumented_bits[dbyte] : indexed_bits[dbyte];
                    memcpy(working_area, mnemonic, DisassemblyOpLen);
                } else if (!disassembly_settings.use_db ||
                           memcmp(indexed[dbyte], mnemonicsZ80[dbyte], DisassemblyOpLen)) {
                    memcpy(working_area, indexed[dbyte], DisassemblyOpLen);
                } else {
                    strcpy(working_area, "DB &");
                    defb = 1;
                    dbyte = first_byte;
                    out_data->next_address = static_cast<word>(in_address + 1);
                    snprintf(out_data->str_out_hexcode,
                             sizeof(out_data->str_out_hexcode),
                             "%02X ", first_byte);
                    out_data->str_out_remark[0] = make_byte_char(first_byte);
                    out_data->str_out_remark[1] = '\0';
                }
                break;
            }
            default:
                memcpy(working_area, mnemonicsZ80[dbyte], DisassemblyOpLen);
                break;
        }
    } else {
        memcpy(working_area, mnemonics8080[dbyte], DisassemblyOpLen);
        if (disassembly_settings.use_db && working_area[0] == '?') {
            strcpy(working_area, "DB &");
            defb = 1;
        }
    }

    if (disassembly_settings.platform ==
            DebuggerDisassemblyPlatform::ZilogZ80 &&
        strcmp(working_area, "???") == 0) {
        working_area[0] = '\0';
    }

    if (defb) {
        // defb?
        sprintf(&working_area[strlen(working_area)], "%02X", dbyte);
    } else {
        // word
        if ((find_ptr = strstr(working_area, "#&")) != NULL) {
            fetch_fill_byte();
            fetch_fill_byte2();
            str_src = working_area;
            str_dest = working_area2;
            memset(working_area2, 0, LenWorkingArea);
            do {
                *str_dest++ = *str_src++;
            } while (str_src < find_ptr);
            *str_dest++ = '&';
            sprintf(str_dest, "%04X",((dbyte2 << 8) | dbyte));
            str_dest += 4;
            str_src += 2;
            do {} while (!((*str_dest++ = *str_src++) == '\0'));
            memset(working_area, 0, LenWorkingArea);
            memcpy(working_area, working_area2, LenWorkingArea);
        }

        // relative byte
        if ((find_ptr = strstr(working_area, "#@")) != NULL) {
            if (offset_first) {
                dbyte = offset;
            } else {
                fetch_fill_byte();
            }
            str_src = working_area;
            str_dest = working_area2;
            memset(working_area2, 0, LenWorkingArea);
            do {
                *str_dest++ = *str_src++;
            } while (str_src < find_ptr);
            if ((!memcmp(find_ptr-2, "IX", 2)) || (!memcmp(find_ptr-2, "IY", 2))) {
                if (dbyte > 127) {
                    strcpy(str_dest, "-&");
                    sprintf(str_dest+2, "%02X", (256-dbyte));
                } else {
                    strcpy(str_dest, "+&");
                    sprintf(str_dest+2, "%02X", (dbyte));
                }
            } else {
                *str_dest++ = '&';
                sprintf(str_dest, "%04X",((out_data->next_address-1)+((dbyte & 128)?(-(255-dbyte)):(dbyte+1))));
            }
            str_dest += 4;
            str_src += 2;
            do {} while (!((*str_dest++ = *str_src++) == '\0'));
            memset(working_area, 0, LenWorkingArea);
            memcpy(working_area, working_area2, LenWorkingArea);
        }

        // byte
        if ((find_ptr = strstr(working_area, "#*")) != NULL) {
            fetch_fill_byte();
            str_src = working_area;
            str_dest = working_area2;
            memset(working_area2, 0, LenWorkingArea);
            do {
                *str_dest++ = *str_src++;
            } while (str_src < find_ptr);
            *str_dest++ = '&';
            sprintf(str_dest, "%02X", dbyte);
            str_dest += 2;
            str_src += 2;
            do {} while (!((*str_dest++ = *str_src++) == '\0'));
            memset(working_area, 0, LenWorkingArea);
            memcpy(working_area, working_area2, LenWorkingArea);
        }
    }

    // split out opcode/parameter
    if ((find_ptr = strstr(working_area, " ")) != NULL) {
        str_src = working_area;
        str_dest = out_data->str_out_opcode;
        do {
            *str_dest++ = *str_src++;
        } while (str_src < find_ptr);
        str_src++;
        str_dest = out_data->str_out_parameter;
        do {} while (!((*str_dest++ = *str_src++) == '\0'));
    } else {
        memcpy(out_data->str_out_opcode, working_area, 4);
    }

    if (!disassembly_settings.capital) {
        str_dest = out_data->str_out_opcode;
        do {
            if (*str_dest == '\0') break;
            *str_dest = static_cast<char>(tolower(
                static_cast<unsigned char>(*str_dest)));
            str_dest++;
        } while (1);
    }
}

#undef fill_byte
#undef fetch_fill_byte
#undef fetch_fill_byte2

byte Debugger::get_byte_debug(word address) {
    return memory.banks[get_debug_page(address)][address & Memory::BankAddressMask].data;
}

int Debugger::get_debug_page(word address) const {
    const int address_page = address >> 14;
    switch (memory_view_state.view) {
        case DebuggerMemoryView::Read:
            return memory.page_read[address_page];
        case DebuggerMemoryView::Write:
            return memory.page_write[address_page];
        case DebuggerMemoryView::Manual:
            if (address_page == 0 && memory_view_state.lower_rom_enabled) {
                return Memory::OsRom;
            }
            if (address_page == 3 && memory_view_state.upper_rom_enabled) {
                return Memory::ExpansionRomBegin + memory_view_state.expansion_rom;
            }
            return memory_view_state.pages[static_cast<size_t>(address_page)];
    }
    return memory.page_read[address_page];
}

int Debugger::is_walkpoint(word address) {
    const auto& cell = memory.banks[get_debug_page(address)][address & Memory::BankAddressMask];
    return (cell.debug_flags & Memory::WalkpointFlag) != 0;
}

int Debugger::is_breakpoint(word address) {
    return memory.has_breakpoint(get_debug_page(address), address & Memory::BankAddressMask);
}

void Debugger::set_walkpoint(word address) {
    memory.banks[memory.page_read[address >> 14]][address & Memory::BankAddressMask].debug_flags |= Memory::WalkpointFlag;
#ifdef ANYCPC_Z80_TRACE
    z80_trace::walkpoint(address);
#endif
}

void Debugger::capture_memory_views(DebuggerSnapshot& snapshot, word disassembly_address, int disassembly_line_count,
                                  word stack_address, int stack_line_count, word hexdump_address, int hexdump_line_count) {
    snapshot.memory_view = get_memory_view_state();

    word address = disassembly_address;
    snapshot.disassembly.reserve(disassembly_line_count);
    for (int i = 0; i < disassembly_line_count; ++i) {
        disassembly_t source;
        disassemble(address, &source);

        DebuggerDisassemblyLine line;
        line.address = address;
        line.current_pc = address == snapshot.pc;
        line.breakpoint = is_breakpoint(address) != 0;
        line.walkpoint = is_walkpoint(address) != 0;
        line.hexcode = source.str_out_hexcode;
        line.opcode = source.str_out_opcode;
        line.parameter = source.str_out_parameter;
        line.remark = source.str_out_remark;
        snapshot.disassembly.push_back(std::move(line));
        address = source.next_address;
    }

    snapshot.stack.reserve(stack_line_count);
    address = stack_address;
    for (int i = 0; i < stack_line_count; ++i) {
        snapshot.stack.push_back({address, read_debug_word(address), address == snapshot.sp});
        address += 2;
    }

    snapshot.hexdump.reserve(hexdump_line_count);
    address = hexdump_address;
    for (int line_index = 0; line_index < hexdump_line_count; ++line_index) {
        DebuggerHexdumpLine line;
        line.address = address;
        for (size_t byte_index = 0; byte_index < line.bytes.size(); ++byte_index) {
            line.bytes[byte_index] = read_debug_byte(
                static_cast<word>(address + byte_index));
        }
        snapshot.hexdump.push_back(std::move(line));
        address += 16;
    }
}
