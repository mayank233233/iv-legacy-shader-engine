#pragma once
#include "voxelcraft/block.hpp"
#include "voxelcraft/texture_atlas.hpp"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>
namespace voxelcraft {
struct MeshVertex{float x,y,z,nx,ny,nz;std::uint8_t r,g,b,a;std::uint16_t texture;float u,v;};
struct Mesh{std::vector<MeshVertex> vertices;std::size_t quadCount=0;std::size_t byteSize()const noexcept{return vertices.size()*sizeof(MeshVertex);}};
using BlockSampler=std::function<BlockId(int,int,int)>;
using TextureUvSampler=std::function<TextureUv(std::uint16_t)>;
using LightSampler=std::function<std::uint8_t(int,int,int)>;
class GreedyMesher{
public:
 static Mesh build(const BlockSampler& sample,const BlockRegistry& registry=BlockRegistry::defaults(),
                   const TextureUvSampler& uvSampler={},const LightSampler& lightSampler={});
 static void append(Mesh& destination,const BlockSampler& sample,
                    const BlockRegistry& registry=BlockRegistry::defaults(),
                    const TextureUvSampler& uvSampler={},const LightSampler& lightSampler={},
                    float yOffset=0.0f);
 static std::size_t countVisibleUnitFaces(const BlockSampler& sample,const BlockRegistry& registry=BlockRegistry::defaults());
};
} // namespace voxelcraft
