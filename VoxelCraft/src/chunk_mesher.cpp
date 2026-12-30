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

        // Resolve the six adjacent section pointers once. The greedy sweep
        // repeatedly samples the same chunk borders; routing those reads
        // through ChunkManager's std::map for every face is unnecessary.
        // A missing neighbour remains air/light-zero, matching world sampling.
        const ChunkSection* west = nullptr;
        const ChunkSection* east = nullptr;
        const ChunkSection* north = nullptr;
        const ChunkSection* south = nullptr;
        if (position.x > std::numeric_limits<std::int32_t>::min()) {
            const Chunk* neighbour = world.findChunk({position.x - 1, position.z});
            west = neighbour ? neighbour->section(sectionIndex) : nullptr;
        }
        if (position.x < std::numeric_limits<std::int32_t>::max()) {
            const Chunk* neighbour = world.findChunk({position.x + 1, position.z});
            east = neighbour ? neighbour->section(sectionIndex) : nullptr;
        }
        if (position.z > std::numeric_limits<std::int32_t>::min()) {
            const Chunk* neighbour = world.findChunk({position.x, position.z - 1});
            north = neighbour ? neighbour->section(sectionIndex) : nullptr;
        }
        if (position.z < std::numeric_limits<std::int32_t>::max()) {
            const Chunk* neighbour = world.findChunk({position.x, position.z + 1});
            south = neighbour ? neighbour->section(sectionIndex) : nullptr;
        }
        const ChunkSection* below = sectionIndex > 0
            ? chunk->section(sectionIndex - 1) : nullptr;
        const ChunkSection* above = sectionIndex + 1 < chunk->sectionCount()
            ? chunk->section(sectionIndex + 1) : nullptr;

        const BlockSampler block = [section, west, east, north, south, below, above]
            (int x, int y, int z) -> BlockId {
                if (x >= 0 && x < 16 && y >= 0 && y < 16 && z >= 0 && z < 16)
                    return section->get(x, y, z);
                if (x < 0 && west && y >= 0 && y < 16 && z >= 0 && z < 16)
                    return west->get(15, y, z);
                if (x >= 16 && east && y >= 0 && y < 16 && z >= 0 && z < 16)
                    return east->get(0, y, z);
                if (z < 0 && north && x >= 0 && x < 16 && y >= 0 && y < 16)
                    return north->get(x, y, 15);
                if (z >= 16 && south && x >= 0 && x < 16 && y >= 0 && y < 16)
                    return south->get(x, y, 0);
                if (y < 0 && below && x >= 0 && x < 16 && z >= 0 && z < 16)
                    return below->get(x, 15, z);
                if (y >= 16 && above && x >= 0 && x < 16 && z >= 0 && z < 16)
                    return above->get(x, 0, z);
                return kAir;
            };

        const LightSampler light = [section, west, east, north, south, below, above]
            (int x, int y, int z) -> std::uint8_t {
                const ChunkSection* source = section;
                int localX = x, localY = y, localZ = z;
                if (x < 0 && west && y >= 0 && y < 16 && z >= 0 && z < 16) {
                    source = west; localX = 15;
                } else if (x >= 16 && east && y >= 0 && y < 16 && z >= 0 && z < 16) {
                    source = east; localX = 0;
                } else if (z < 0 && north && x >= 0 && x < 16 && y >= 0 && y < 16) {
                    source = north; localZ = 15;
                } else if (z >= 16 && south && x >= 0 && x < 16 && y >= 0 && y < 16) {
                    source = south; localZ = 0;
                } else if (y < 0 && below && x >= 0 && x < 16 && z >= 0 && z < 16) {
                    source = below; localY = 15;
                } else if (y >= 16 && above && x >= 0 && x < 16 && z >= 0 && z < 16) {
                    source = above; localY = 0;
                } else if (x < 0 || x >= 16 || y < 0 || y >= 16 || z < 0 || z >= 16) {
                    return 0;
                }
                return std::max(source->skyLight(localX, localY, localZ),
                                source->blockLight(localX, localY, localZ));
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
