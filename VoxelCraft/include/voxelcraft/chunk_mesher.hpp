#pragma once
#include "voxelcraft/greedy_mesher.hpp"
#include <map>
#include <vector>
#include "voxelcraft/world.hpp"
#include "voxelcraft/greedy_mesher.hpp"

namespace voxelcraft {

// Builds one resident chunk by meshing each 16^3 section against the full
// chunk manager, so loaded neighbours and vertical section boundaries hide
// internal faces correctly. Vertex coordinates remain chunk-local.
class ChunkMesher {
public:
    static Mesh build(const ChunkManager& world, ChunkPos position,
                      const TextureUvSampler& uvSampler = {});
};

struct ChunkMeshDrawRange {
    std::size_t firstVertex = 0;
    std::size_t vertexCount = 0;
};

struct CombinedChunkMesh {
    std::vector<MeshVertex> vertices;
    std::map<ChunkPos, ChunkMeshDrawRange> ranges;
};

class ChunkMeshBatcher {
public:
    // Converts chunk-local meshes into one world-space vertex stream with
    // stable per-chunk ranges suitable for OpenGL MultiDrawArrays.
    static CombinedChunkMesh build(const std::map<ChunkPos, Mesh>& meshes);
};

} // namespace voxelcraft
