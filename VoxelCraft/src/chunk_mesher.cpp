#include "voxelcraft/chunk_mesher.hpp"
#include <algorithm>
#include <cstdint>
#include <limits>

namespace voxelcraft {

Mesh ChunkMesher::build(const ChunkManager& world, ChunkPos position,
                        const TextureUvSampler& uvSampler) {
    Mesh result;
    const Chunk* chunk = world.findChunk(position);
    if (!chunk) return result;

    const std::int64_t originX = static_cast<std::int64_t>(position.x) * 16;
    const std::int64_t originZ = static_cast<std::int64_t>(position.z) * 16;

    for (std::size_t sectionIndex = 0; sectionIndex < chunk->sectionCount(); ++sectionIndex) {
        const int baseY = static_cast<int>(sectionIndex) * 16;
        const ChunkSection* section = chunk->section(sectionIndex);
        if (!section) continue;

        // The greedy mesher samples thousands of voxels. Most samples belong
        // to this chunk section; serve those directly instead of performing a
        // std::map chunk lookup for every block and light read. Only boundary
        // samples fall back to the world manager so adjacent chunks and
        // vertical section boundaries remain correctly occluded.
        const BlockSampler block = [&world, section, originX, originZ, baseY]
            (int x, int y, int z) -> BlockId {
                if (x >= 0 && x < 16 && y >= 0 && y < 16 && z >= 0 && z < 16) {
                    return section->get(x, y, z);
                }
                const std::int64_t worldX = originX + x;
                const std::int64_t worldZ = originZ + z;
                if (worldX < std::numeric_limits<std::int32_t>::min() ||
                    worldX > std::numeric_limits<std::int32_t>::max() ||
                    worldZ < std::numeric_limits<std::int32_t>::min() ||
                    worldZ > std::numeric_limits<std::int32_t>::max()) {
                    return kAir;
                }
                return world.getBlock(static_cast<std::int32_t>(worldX),
                                      baseY + y,
                                      static_cast<std::int32_t>(worldZ));
            };

        const LightSampler light = [&world, section, originX, originZ, baseY]
            (int x, int y, int z) -> std::uint8_t {
                if (x >= 0 && x < 16 && y >= 0 && y < 16 && z >= 0 && z < 16) {
                    return std::max(section->skyLight(x, y, z),
                                    section->blockLight(x, y, z));
                }
                const std::int64_t worldX = originX + x;
                const std::int64_t worldZ = originZ + z;
                if (worldX < std::numeric_limits<std::int32_t>::min() ||
                    worldX > std::numeric_limits<std::int32_t>::max() ||
                    worldZ < std::numeric_limits<std::int32_t>::min() ||
                    worldZ > std::numeric_limits<std::int32_t>::max()) {
                    return 0;
                }
                const auto ix = static_cast<std::int32_t>(worldX);
                const auto iz = static_cast<std::int32_t>(worldZ);
                return std::max(world.getSkyLight(ix, baseY + y, iz),
                                world.getBlockLight(ix, baseY + y, iz));
            };

        Mesh part = GreedyMesher::build(block, BlockRegistry::defaults(),
                                        uvSampler, light);
        for (auto& vertex : part.vertices) vertex.y += static_cast<float>(baseY);
        result.quadCount += part.quadCount;
        result.vertices.insert(result.vertices.end(),
                               part.vertices.begin(), part.vertices.end());
    }
    return result;
}

} // namespace voxelcraft
