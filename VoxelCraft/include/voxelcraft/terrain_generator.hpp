#pragma once
#include "voxelcraft/chunk.hpp"
#include <cstdint>
namespace voxelcraft {
enum class BiomeKind:std::uint8_t{Plains,Forest,Desert,Snowy,Mountains};
class TerrainGenerator{
public:
 static BiomeKind biomeAt(std::int32_t worldX,std::int32_t worldZ,std::uint32_t seed)noexcept;
 static int surfaceHeight(std::int32_t worldX,std::int32_t worldZ,std::uint32_t seed)noexcept;
 static void populate(Chunk& chunk,std::uint32_t seed);
};
} // namespace voxelcraft
