#include "voxelcraft/crafting.hpp"
namespace voxelcraft {
bool CraftingSystem::craft(Inventory& inv,CraftRecipe recipe)noexcept{
 switch(recipe){
 case CraftRecipe::OakPlanks:
  if(inv.countOf(kOakLog)<1)return false;
  if(!inv.add(kOakPlanks,4))return false;
  return inv.remove(kOakLog,1);
 case CraftRecipe::Sticks:
  if(inv.countOf(kOakPlanks)<2)return false;
  if(!inv.add(kStickItem,4))return false;
  return inv.remove(kOakPlanks,2);
 }
 return false;
}
} // namespace voxelcraft
