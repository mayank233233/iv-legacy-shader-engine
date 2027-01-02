#include "voxelcraft/block.hpp"
namespace voxelcraft {
namespace {
const std::array<BlockDefinition,20> kBlocks{{
 {kAir,"air",false,false,RenderLayer::Translucent,0,0,{{0,0,0,0}},{{0,0,0,0,0,0}},0.0f,0.0f,0.6f,ToolType::None,false,{}, {},false,false},
 {kStone,"stone",true,true,RenderLayer::Opaque,0,15,{{118,118,122,255}},{{1,1,1,1,1,1}},1.5f,6.0f,0.6f,ToolType::Pickaxe,true},
 {kDirt,"dirt",true,true,RenderLayer::Opaque,0,15,{{121,83,54,255}},{{2,2,2,2,2,2}},0.5f,0.5f,0.6f,ToolType::Shovel,false},
 {kGrass,"grass",true,true,RenderLayer::Opaque,0,15,{{92,150,65,255}},{{4,4,2,3,4,4}},0.6f,0.6f,0.6f,ToolType::Shovel,false},
 {kGlass,"glass",true,false,RenderLayer::Translucent,0,1,{{165,211,224,150}},{{5,5,5,5,5,5}},0.3f,0.3f,0.6f,ToolType::None,false},
 {kGlowstone,"glowstone",true,true,RenderLayer::Opaque,15,15,{{235,187,82,255}},{{6,6,6,6,6,6}},0.3f,1.5f,0.6f,ToolType::None,false},
 {kOakLog,"oak_log",true,true,RenderLayer::Opaque,0,15,{{112,82,48,255}},{{7,7,8,8,7,7}},2.0f,2.0f,0.6f,ToolType::Axe,false},
 {kOakLeaves,"oak_leaves",true,false,RenderLayer::Cutout,0,1,{{70,132,55,235}},{{9,9,9,9,9,9}},0.2f,0.2f,0.6f,ToolType::Shears,false},
 {kOakPlanks,"oak_planks",true,true,RenderLayer::Opaque,0,15,{{174,134,82,255}},{{10,10,10,10,10,10}},2.0f,3.0f,0.6f,ToolType::Axe,false},
 {kSand,"sand",true,true,RenderLayer::Opaque,0,15,{{215,202,142,255}},{{11,11,11,11,11,11}},0.5f,0.5f,0.6f,ToolType::Shovel,false},
 {kWater,"water",false,false,RenderLayer::Translucent,0,2,{{65,123,194,150}},{{12,12,12,12,12,12}},100.0f,100.0f,0.6f,ToolType::None,false,{}, {},false,true},
 {kCoalOre,"coal_ore",true,true,RenderLayer::Opaque,0,15,{{74,74,76,255}},{{13,13,13,13,13,13}},3.0f,3.0f,0.6f,ToolType::Pickaxe,true},
 {kGravel,"gravel",true,true,RenderLayer::Opaque,0,15,{{128,126,121,255}},{{14,14,14,14,14,14}},0.6f,0.6f,0.6f,ToolType::Shovel,false},
 {kSnowBlock,"snow_block",true,true,RenderLayer::Opaque,0,15,{{238,244,250,255}},{{15,15,15,15,15,15}},0.2f,0.2f,0.6f,ToolType::Shovel,false},
 {kIce,"ice",true,false,RenderLayer::Translucent,0,3,{{153,205,235,190}},{{16,16,16,16,16,16}},0.5f,0.5f,0.98f,ToolType::None,false},
 {kSpruceLog,"spruce_log",true,true,RenderLayer::Opaque,0,15,{{91,66,43,255}},{{17,17,18,18,17,17}},2.0f,2.0f,0.6f,ToolType::Axe,false},
 {kSpruceLeaves,"spruce_leaves",true,false,RenderLayer::Cutout,0,1,{{48,91,65,235}},{{19,19,19,19,19,19}},0.2f,0.2f,0.6f,ToolType::Shears,false},
 {kIronOre,"iron_ore",true,true,RenderLayer::Opaque,0,15,{{151,126,111,255}},{{20,20,20,20,20,20}},3.0f,3.0f,0.6f,ToolType::Pickaxe,true},
 {kCopperOre,"copper_ore",true,true,RenderLayer::Opaque,0,15,{{190,111,76,255}},{{21,21,21,21,21,21}},3.0f,3.0f,0.6f,ToolType::Pickaxe,true},
 {kCactus,"cactus",true,true,RenderLayer::Opaque,0,15,{{72,143,64,255}},{{22,22,22,22,22,22}},0.4f,0.4f,0.6f,ToolType::None,false},
}};
const BlockDefinition kFallback{kAir,"unknown",false,false,RenderLayer::Translucent,0,0,{{0,0,0,0}},{{0,0,0,0,0,0}},0.0f,0.0f,0.6f,ToolType::None,false,{}, {},false,false};
}
const BlockDefinition& BlockRegistry::get(BlockId id)const noexcept{return id<kBlocks.size()?kBlocks[id]:kFallback;}
bool BlockRegistry::shouldRenderFace(BlockId own,BlockId neighbour)const noexcept{
 if(own==kAir)return false;
 if(neighbour==kAir)return true;
 if(own==neighbour)return false;
 return !get(neighbour).occludes;
}
const BlockRegistry& BlockRegistry::defaults()noexcept{static const BlockRegistry r;return r;}
} // namespace voxelcraft
