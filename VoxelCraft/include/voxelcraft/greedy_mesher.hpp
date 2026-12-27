#pragma once
#include "voxelcraft/block.hpp"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace voxelcraft {
struct MeshVertex {
    float x, y, z;
    float nx, ny, nz;
    std::uint8_t r, g, b, a;
    std::uint16_t texture;
};

struct Mesh {
    std::vector<MeshVertex> vertices;
    std::size_t quadCount = 0;
    std::size_t byteSize() const noexcept { return vertices.size() * sizeof(MeshVertex); }
};

using BlockSampler = std::function<BlockId(int, int, int)>;

class GreedyMesher {
public:
    static Mesh build(const BlockSampler& sample, const BlockRegistry& registry = BlockRegistry::defaults());
    static std::size_t countVisibleUnitFaces(const BlockSampler& sample,
        const BlockRegistry& registry = BlockRegistry::defaults());
};
} // namespace voxelcraft
