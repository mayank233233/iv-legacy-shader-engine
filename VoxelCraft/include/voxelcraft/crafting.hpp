#pragma once
#include "voxelcraft/inventory.hpp"
#include <cstdint>
namespace voxelcraft {
enum class CraftRecipe:std::uint8_t{OakPlanks=1,Sticks=2};
class CraftingSystem{
public:
 static bool craft(Inventory& inventory,CraftRecipe recipe)noexcept;
};
} // namespace voxelcraft
