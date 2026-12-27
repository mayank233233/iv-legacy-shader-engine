#pragma once
#include "voxelcraft/chunk.hpp"
#include <cstdint>

namespace voxelcraft {

class TerrainGenerator {
public:
    // Returns the highest solid block Y for the given world column.
    static int surfaceHeight(std::int32_t worldX, std::int32_t worldZ,
                             std::uint32_t seed) noexcept;
    // Populates a newly-created chunk using deterministic original terrain.
    // This writes directly to the chunk so generated blocks are not marked as
    // player edits and can safely be regenerated after eviction.
    static void populate(Chunk& chunk, std::uint32_t seed);
};

} // namespace voxelcraft
