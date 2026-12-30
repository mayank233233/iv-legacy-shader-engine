#include "voxelcraft/crafting.hpp"
#include "voxelcraft/item_catalog.hpp"
namespace voxelcraft {
bool CraftingSystem::craft(Inventory& inv,CraftRecipe recipe)noexcept{
 const auto& items=ItemRegistry::defaults();
 const ItemId oakLog=items.find("minecraft:oak_log");
 const ItemId oakPlanks=items.find("minecraft:oak_planks");
 const ItemId stick=items.find("minecraft:stick");
 switch(recipe){
 case CraftRecipe::OakPlanks:
  if(inv.countOf(oakLog)<1)return false;
  if(!inv.add(oakPlanks,4))return false;
  return inv.remove(oakLog,1);
 case CraftRecipe::Sticks:
  if(inv.countOf(oakPlanks)<2)return false;
  if(!inv.add(stick,4))return false;
  return inv.remove(oakPlanks,2);
 }
 return false;
}
} // namespace voxelcraft
