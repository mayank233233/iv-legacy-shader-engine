#pragma once
#include "voxelcraft/world.hpp"
#include <filesystem>
#include <string>

namespace voxelcraft {
class WorldStore {
public:
    static bool save(const ChunkManager& world, const std::filesystem::path& path, std::string* error = nullptr);
    static bool load(ChunkManager& world, const std::filesystem::path& path, std::string* error = nullptr);
};
} // namespace voxelcraft
