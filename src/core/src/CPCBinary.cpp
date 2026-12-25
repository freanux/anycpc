#include "CPC.hpp"

#include "Exception.hpp"

#include <cstddef>

void CPC::load_binary(const std::vector<byte>& data, word address)
{
    const size_t start = address;
    if (data.empty()) {
        throw Exception("The binary file is empty.");
    }
    if (data.size() > 0x10000u - start) {
        throw Exception("The binary file does not fit before address FFFF.");
    }

    for (size_t offset = 0; offset < data.size(); ++offset) {
        const size_t destination = start + offset;
        Memory::banks[destination >> 14][destination & Memory::BankAddressMask].data = data[offset];
    }
}
