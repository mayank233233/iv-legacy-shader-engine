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
        // Empty sections cannot contribute visible faces. Avoid the full greedy
        // sweep (6 directions x 17 planes x 256 cells) for common air-only
        // vertical space above terrain and caves.
        if (!section || section->nonAirBlockCount() == 0) continue;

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

        // Append each section directly to the chunk mesh. This avoids a
        // temporary vertex vector, a second copy of every section vertex,
        // and a separate pass to apply the section's Y offset.
        GreedyMesher::append(result, block, BlockRegistry::defaults(),
                             uvSampler, light, static_cast<float>(baseY));
    }
    return result;
}

CombinedChunkMesh ChunkMeshBatcher::build(const std::map<ChunkPos, Mesh>& meshes) {
    CombinedChunkMesh result;
    std::size_t totalVertices = 0;
    for (const auto& entry : meshes) totalVertices += entry.second.vertices.size();
    result.vertices.reserve(totalVertices);

    for (const auto& entry : meshes) {
        const Mesh& mesh = entry.second;
        if (mesh.vertices.empty()) continue;
        ChunkMeshDrawRange range;
        range.firstVertex = result.vertices.size();
        range.vertexCount = mesh.vertices.size();
        const float worldX = static_cast<float>(static_cast<double>(entry.first.x) * 16.0);
        const float worldZ = static_cast<float>(static_cast<double>(entry.first.z) * 16.0);
        for (const MeshVertex& source : mesh.vertices) {
            MeshVertex vertex = source;
            vertex.x += worldX;
            vertex.z += worldZ;
            result.vertices.push_back(vertex);
        }
        result.ranges.emplace(entry.first, range);
    }
    return result;
}

} // namespace voxelcraft
