#include "voxelcraft/block.hpp"
namespace voxelcraft {
namespace {
const std::array<BlockDefinition,19> kBlocks{{
 {kAir,"air",false,false,RenderLayer::Translucent,0,0,{{0,0,0,0}},{{0,0,0,0,0,0}},0.0f,0.0f,0.6f,ToolType::None,false,{}, {},false,false},
 {kStone,"stone",true,true,RenderLayer::Opaque,0,15,{{1,1,1,1,1,1}},{{13,13,13,13,13,13}},1.5f,6.0f,0.6f,ToolType::Pickaxe,true},
 {kDirt,"dirt",true,true,RenderLayer::Opaque,0,15,{{2,2,2,2,2,2}},{{10,10,10,10,10,10}},0.5f,0.5f,0.6f,ToolType::Shovel,false},
 {kGrass,"grass",true,true,RenderLayer::Opaque,0,15,{{4,4,2,3,4,4}},{{4,4,2,3,4,4}},0.6f,0.6f,0.6f,ToolType::Shovel,false},
 {kGlass,"glass",true,false,RenderLayer::Translucent,0,1,{{5,5,5,5,5,5}},{{12,12,12,12,12,12}},0.3f,0.3f,0.6f,ToolType::None,false},
 {kGlowstone,"glowstone",true,true,RenderLayer::Opaque,15,15,{{6,6,6,6,6,6}},{{6,6,6,6,6,6}},0.3f,1.5f,0.6f,ToolType::None,false},
 {kOakLog,"oak_log",true,true,RenderLayer::Opaque,0,15,{{7,7,8,8,7,7}},{{7,7,8,8,7,7}},2.0f,2.0f,0.6f,ToolType::Axe,false},
 {kOakLeaves,"oak_leaves",true,false,RenderLayer::Cutout,0,1,{{9,9,9,9,9,9}},{{9,9,9,9,9,9}},0.2f,0.2f,0.6f,ToolType::Shears,false},
 {kOakPlanks,"oak_planks",true,true,RenderLayer::Opaque,0,15,{{10,10,10,10,10,10}},{{11,11,11,11,11,11}},2.0f,3.0f,0.6f,ToolType::Axe,false},
 {kSand,"sand",true,true,RenderLayer::Opaque,0,15,{{11,11,11,11,11,11}},{{2,2,2,2,2,2}},0.5f,0.5f,0.6f,ToolType::Shovel,false},
 {kWater,"water",false,false,RenderLayer::Translucent,0,2,{{12,12,12,12,12,12}},{{5,5,5,5,5,5}},100.0f,100.0f,0.6f,ToolType::None,false,{}, {},false,true},
 {kCoalOre,"coal_ore",true,true,RenderLayer::Opaque,0,15,{{13,13,13,13,13,13}},{{1,1,1,1,1,1}},3.0f,3.0f,0.6f,ToolType::Pickaxe,true},
 {kGravel,"gravel",true,true,RenderLayer::Opaque,0,15,{{14,14,14,14,14,14}},{{14,14,14,14,14,14}},0.6f,0.6f,0.6f,ToolType::Shovel,false},
 {kSnowBlock,"snow_block",true,true,RenderLayer::Opaque,0,15,{{15,15,15,15,15,15}},{{15,15,15,15,15,15}},0.2f,0.2f,0.6f,ToolType::Shovel,false},
 {kIce,"ice",true,false,RenderLayer::Translucent,0,3,{{16,16,16,16,16,16}},{{16,16,16,16,16,16}},0.5f,0.5f,0.98f,ToolType::None,false},
 {kSpruceLog,"spruce_log",true,true,RenderLayer::Opaque,0,15,{{17,17,18,18,17,17}},{{1,1,2,2,1,1}},2.0f,2.0f,0.6f,ToolType::Axe,false},
 {kSpruceLeaves,"spruce_leaves",true,false,RenderLayer::Cutout,0,1,{{19,19,19,19,19,19}},{{3,3,3,3,3,3}},0.2f,0.2f,0.6f,ToolType::Shears,false},
 {kIronOre,"iron_ore",true,true,RenderLayer::Opaque,0,15,{{20,20,20,20,20,20}},{{1,1,1,1,1,1}},3.0f,3.0f,0.6f,ToolType::Pickaxe,true},
 {kCopperOre,"copper_ore",true,true,RenderLayer::Opaque,0,15,{{21,21,21,21,21,21}},{{1,1,1,1,1,1}},3.0f,3.0f,0.6f,ToolType::Pickaxe,true},
}};
const BlockDefinition kFallback{kAir,"unknown",false,false,RenderLayer::Translucent,0,0,{{255,0,255,255}},{{0,0,0,0,0,0}},0.0f,0.0f,0.6f,ToolType::None,false,{}, {},false,false};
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
