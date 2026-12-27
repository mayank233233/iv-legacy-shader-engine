#include "voxelcraft/chunk_mesher.hpp"
#include <algorithm>
#include <cstdint>
#include <limits>
namespace voxelcraft {
Mesh ChunkMesher::build(const ChunkManager& world,ChunkPos position,const TextureUvSampler& uvSampler){
 Mesh result;const Chunk* c=world.findChunk(position);if(!c)return result;
 const std::int64_t ox=static_cast<std::int64_t>(position.x)*16,oz=static_cast<std::int64_t>(position.z)*16;
 for(std::size_t si=0;si<c->sectionCount();++si){const int by=static_cast<int>(si)*16;
  const BlockSampler block=[&world,ox,oz,by](int x,int y,int z)->BlockId{
   const auto wx=ox+x,wz=oz+z;if(wx<std::numeric_limits<std::int32_t>::min()||wx>std::numeric_limits<std::int32_t>::max()||wz<std::numeric_limits<std::int32_t>::min()||wz>std::numeric_limits<std::int32_t>::max())return kAir;
   return world.getBlock(static_cast<std::int32_t>(wx),by+y,static_cast<std::int32_t>(wz));
  };
  const LightSampler light=[&world,ox,oz,by](int x,int y,int z)->std::uint8_t{
   const auto wx=ox+x,wz=oz+z;if(wx<std::numeric_limits<std::int32_t>::min()||wx>std::numeric_limits<std::int32_t>::max()||wz<std::numeric_limits<std::int32_t>::min()||wz>std::numeric_limits<std::int32_t>::max())return 0;
   const auto ix=static_cast<std::int32_t>(wx),iz=static_cast<std::int32_t>(wz);return std::max(world.getSkyLight(ix,by+y,iz),world.getBlockLight(ix,by+y,iz));
  };
  Mesh part=GreedyMesher::build(block,BlockRegistry::defaults(),uvSampler,light);
  for(auto& v:part.vertices)v.y+=static_cast<float>(by);
  result.quadCount+=part.quadCount;result.vertices.insert(result.vertices.end(),part.vertices.begin(),part.vertices.end());
 }
 return result;
}
} // namespace voxelcraft
