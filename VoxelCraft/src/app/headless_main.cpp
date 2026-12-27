#include "voxelcraft/greedy_mesher.hpp"
#include "voxelcraft/world.hpp"
#include <cstdint>
#include <iostream>

int main() {
    using namespace voxelcraft;
    ChunkManager world(32, 4);
    world.createChunk({0,0});
    for (int z=0; z<16; ++z) for (int x=0; x<16; ++x) {
        const std::uint32_t h = static_cast<std::uint32_t>(x*1664525U + z*1013904223U);
        const int height = 3 + static_cast<int>((h >> 27U) & 3U);
        for (int y=0; y<height; ++y) world.setBlock(x,y,z,y==height-1?kGrass:(y<2?kStone:kDirt));
    }
    const auto sampler=[&world](int x,int y,int z){ return world.getBlock(x,y,z); };
    const Mesh mesh=GreedyMesher::build(sampler);
    const std::size_t naive=GreedyMesher::countVisibleUnitFaces(sampler);
    std::cout << "VoxelCraft 0.4.0 core smoke test\n"
              << "Loaded chunks: " << world.loadedChunkCount() << "\n"
              << "Greedy quads: " << mesh.quadCount << "\n"
              << "Naive visible faces: " << naive << "\n"
              << "Mesh memory: " << mesh.byteSize() << " bytes\n"
              << "Chunk memory: " << world.memoryBytes() << " bytes\n";
    return mesh.quadCount > 0 && naive >= mesh.quadCount ? 0 : 1;
}
