#pragma once
#include "voxelcraft/world.hpp"
#include <cstdint>
#include <filesystem>
#include <string>

namespace voxelcraft {
struct WorldMetadata {
    std::uint32_t seed = 0x00C0FFEEU;
    std::uint32_t generatorVersion = 1;
};
class WorldStore {
public:
    static bool save(const ChunkManager& world, const std::filesystem::path& path, std::string* error = nullptr);
    static bool load(ChunkManager& world, const std::filesystem::path& path, std::string* error = nullptr);
    static bool saveMetadata(const WorldMetadata& metadata, const std::filesystem::path& path,
                             std::string* error = nullptr);
    static bool loadMetadata(WorldMetadata& metadata, const std::filesystem::path& path,
                             std::string* error = nullptr);
};
} // namespace voxelcraft
