#pragma once
#include "voxelcraft/greedy_mesher.hpp"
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

} // namespace voxelcraft
