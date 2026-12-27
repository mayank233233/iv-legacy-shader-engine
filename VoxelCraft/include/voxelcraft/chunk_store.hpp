#pragma once
#include "voxelcraft/chunk.hpp"
#include <filesystem>
#include <string>

namespace voxelcraft {

class ChunkStore {
public:
    static std::filesystem::path pathFor(const std::filesystem::path& directory,
                                         ChunkPos position);
    static bool exists(const std::filesystem::path& directory, ChunkPos position) noexcept;
    static bool save(const Chunk& chunk, const std::filesystem::path& path,
                     std::string* error = nullptr);
    static bool load(Chunk& chunk, const std::filesystem::path& path,
                     std::string* error = nullptr);
};

} // namespace voxelcraft
