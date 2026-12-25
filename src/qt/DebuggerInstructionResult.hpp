#ifndef DEBUGGERINSTRUCTIONRESULT_HPP
#define DEBUGGERINSTRUCTIONRESULT_HPP

#include "Types.hpp"

#include <string>

enum class DebuggerInstructionOperation {
    Assemble,
    Find
};

struct DebuggerInstructionResult {
    DebuggerInstructionOperation operation =
        DebuggerInstructionOperation::Assemble;
    bool success = false;
    word address = 0;
    word next_address = 0;
    std::string message;
};

#endif // DEBUGGERINSTRUCTIONRESULT_HPP
