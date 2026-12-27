#pragma once
#include <array>
#include <cstdint>
namespace voxelcraft {
using BlockId=std::uint16_t;
constexpr BlockId kAir=0,kStone=1,kDirt=2,kGrass=3,kGlass=4,kGlowstone=5;
constexpr BlockId kOakLog=6,kOakLeaves=7,kOakPlanks=8,kSand=9,kWater=10,kCoalOre=11;
constexpr BlockId kAppleItem=100,kStickItem=101;
enum class RenderLayer:std::uint8_t{Opaque,Cutout,Translucent};
struct BlockDefinition {
 BlockId id;const char* name;bool solid;bool occludes;RenderLayer layer;
 std::uint8_t lightEmission;std::uint8_t lightOpacity;
 std::array<std::uint8_t,4> color;std::array<std::uint16_t,6> faceTextures;
};
class BlockRegistry {
public:
 const BlockDefinition& get(BlockId id)const noexcept;
 bool shouldRenderFace(BlockId own,BlockId neighbour)const noexcept;
 static const BlockRegistry& defaults()noexcept;
private:BlockRegistry()=default;
};
} // namespace voxelcraft
