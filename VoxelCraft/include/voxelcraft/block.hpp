#pragma once
#include <array>
#include <cstdint>
namespace voxelcraft {
using BlockId=std::uint16_t;
constexpr BlockId kAir=0,kStone=1,kDirt=2,kGrass=3,kGlass=4,kGlowstone=5;
constexpr BlockId kOakLog=6,kOakLeaves=7,kOakPlanks=8,kSand=9,kWater=10,kCoalOre=11;
constexpr BlockId kGravel=12,kSnowBlock=13,kIce=14,kSpruceLog=15,kSpruceLeaves=16,kIronOre=17,kCopperOre=18,kCactus=19;
enum class RenderLayer:std::uint8_t{Opaque,Cutout,Translucent};
enum class ToolType:std::uint8_t{None,Pickaxe,Axe,Shovel,Hoe,Shears};
struct BlockShape {
 float minX=0.0f,minY=0.0f,minZ=0.0f;
 float maxX=1.0f,maxY=1.0f,maxZ=1.0f;
};
struct BlockDefinition {
 BlockId id;const char* name;bool solid;bool occludes;RenderLayer layer;
 std::uint8_t lightEmission;std::uint8_t lightOpacity;
 std::array<std::uint8_t,4> color;std::array<std::uint16_t,6> faceTextures;
 // Prototype interaction data. Values are provisional until checked against
 // the exact Java 26.4.1 reference fixtures; they are not parity claims.
 float hardness=0.0f;
 float blastResistance=0.0f;
 float friction=0.6f;
 ToolType preferredTool=ToolType::None;
 bool requiresCorrectTool=false;
 // Local-space shapes; defaults describe a full unit cube.
 BlockShape collisionShape{};
 BlockShape selectionShape{};
 bool hasCollisionShape=true;
 bool hasSelectionShape=true;
};
class BlockRegistry {
public:
 const BlockDefinition& get(BlockId id)const noexcept;
 bool shouldRenderFace(BlockId own,BlockId neighbour)const noexcept;
 static const BlockRegistry& defaults()noexcept;
private:BlockRegistry()=default;
};
} // namespace voxelcraft
