#ifndef ROMSOURCE_HPP
#define ROMSOURCE_HPP

#include "EmulationTypes.hpp"

#include <array>
#include <string>

enum class RomSourceType {
    Empty,
    BuiltIn,
    File
};

struct RomSource {
    RomSourceType type = RomSourceType::Empty;
    std::string name;

    bool is_empty() const { return type == RomSourceType::Empty; }
    bool operator==(const RomSource& other) const {
        return type == other.type && name == other.name;
    }
};

inline constexpr ModelType DefaultCpcModel = ModelType::CPC6128;
inline constexpr std::array<ModelType, 3> StandardCpcModels{
    ModelType::CPC464, ModelType::CPC664, ModelType::CPC6128
};

struct MachineConfiguration {
    ModelType model = DefaultCpcModel;
    std::array<RomSource, 17> roms;
    MemorySize memory = MemorySize::K128;
};

inline constexpr MemorySize model_memory_size(ModelType model) {
    return model == ModelType::CPC464 || model == ModelType::CPC664
        ? MemorySize::K64 : MemorySize::K128;
}

inline std::array<RomSource, 17> model_rom_sources(ModelType model) {
    std::array<RomSource, 17> sources;
    switch (model) {
        case ModelType::CPC464:
            sources[0] = {RomSourceType::BuiltIn, "roms/os464.rom"};
            sources[1] = {RomSourceType::BuiltIn, "roms/basic464.rom"};
            return sources;
        case ModelType::CPC664:
            sources[0] = {RomSourceType::BuiltIn, "roms/os664.rom"};
            sources[1] = {RomSourceType::BuiltIn, "roms/basic664.rom"};
            break;
        case ModelType::CPC6128:
            sources[0] = {RomSourceType::BuiltIn, "roms/os6128.rom"};
            sources[1] = {RomSourceType::BuiltIn, "roms/basic6128.rom"};
            break;
        case ModelType::Custom:
            return sources;
    }
    sources[8] = {RomSourceType::BuiltIn, "roms/amsdos.rom"};
    return sources;
}

inline MachineConfiguration model_configuration(ModelType model) {
    return {model, model_rom_sources(model), model_memory_size(model)};
}

inline ModelType matching_cpc_model(const std::array<RomSource, 17>& roms, MemorySize memory) {
    for (ModelType model : StandardCpcModels) {
        if (memory != model_memory_size(model)) continue;
        const auto standard_roms = model_rom_sources(model);
        if (!(roms[0] == standard_roms[0] && roms[1] == standard_roms[1])) continue;
        if (standard_roms[8].is_empty() || roms[8] == standard_roms[8]) return model;
    }
    return ModelType::Custom;
}

#endif // ROMSOURCE_HPP
