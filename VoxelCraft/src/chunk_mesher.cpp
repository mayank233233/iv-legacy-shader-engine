#include "voxelcraft/chunk_mesher.hpp"
#include <cstdint>
#include <limits>

namespace voxelcraft {

Mesh ChunkMesher::build(const ChunkManager& world, ChunkPos position,
                        const TextureUvSampler& uvSampler) {
    Mesh combined;
    const Chunk* chunk = world.findChunk(position);
    if (!chunk) return combined;

    const std::int64_t originX = static_cast<std::int64_t>(position.x) * kChunkWidth;
    const std::int64_t originZ = static_cast<std::int64_t>(position.z) * kChunkWidth;

    for (std::size_t sectionIndex = 0; sectionIndex < chunk->sectionCount(); ++sectionIndex) {
        const int baseY = static_cast<int>(sectionIndex) * kSectionHeight;
        const BlockSampler sample = [&world, originX, originZ, baseY](int x, int y, int z) -> BlockId {
            const std::int64_t worldX = originX + x;
            const std::int64_t worldZ = originZ + z;
            const int worldY = baseY + y;
            if (worldX < std::numeric_limits<std::int32_t>::min() ||
                worldX > std::numeric_limits<std::int32_t>::max() ||
                worldZ < std::numeric_limits<std::int32_t>::min() ||
                worldZ > std::numeric_limits<std::int32_t>::max()) {
                return kAir;
            }
            return world.getBlock(static_cast<std::int32_t>(worldX), worldY,
                                  static_cast<std::int32_t>(worldZ));
        };

        Mesh sectionMesh = GreedyMesher::build(sample, BlockRegistry::defaults(), uvSampler);
        for (MeshVertex& vertex : sectionMesh.vertices) {
            vertex.y += static_cast<float>(baseY);
        }
        combined.quadCount += sectionMesh.quadCount;
        combined.vertices.insert(combined.vertices.end(),
                                  sectionMesh.vertices.begin(), sectionMesh.vertices.end());
    }
    return combined;
}

} // namespace voxelcraft
