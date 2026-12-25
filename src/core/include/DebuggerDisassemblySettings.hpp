#ifndef DEBUGGERDISASSEMBLYSETTINGS_HPP
#define DEBUGGERDISASSEMBLYSETTINGS_HPP

enum class DebuggerDisassemblyPlatform {
    ZilogZ80,
    Intel8080
};

struct DebuggerDisassemblySettings {
    DebuggerDisassemblyPlatform platform = DebuggerDisassemblyPlatform::ZilogZ80;
    bool capital = false;
    bool use_db = false;
};

#endif // DEBUGGERDISASSEMBLYSETTINGS_HPP
