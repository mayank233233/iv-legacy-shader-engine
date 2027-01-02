#include "voxelcraft/crafting.hpp"
#include "voxelcraft/item_catalog.hpp"
#include <array>

namespace voxelcraft {
namespace {
const std::array<CraftRecipeDefinition,static_cast<std::size_t>(CraftRecipe::Count)>& recipes() noexcept {
 static const auto values=[] {
  const auto& items=ItemRegistry::defaults();
  const auto id=[&items](const char* name){return items.find(name);};
  using R=CraftRecipe;
  using I=RecipeIngredient;
  return std::array<CraftRecipeDefinition,static_cast<std::size_t>(CraftRecipe::Count)>{{
   {R::OakPlanks,"Oak Planks",{{{id("minecraft:oak_log"),1},{},{}}},1,id("minecraft:oak_planks"),4},
   {R::Sticks,"Sticks",{{{id("minecraft:oak_planks"),2},{},{}}},1,id("minecraft:stick"),4},
   {R::CraftingTable,"Crafting Table",{{{id("minecraft:oak_planks"),4},{},{}}},1,id("minecraft:crafting_table"),1},
   {R::Torch,"Torches",{{{id("minecraft:coal"),1},{id("minecraft:stick"),1},{}}},2,id("minecraft:torch"),4},
   {R::Chest,"Chest",{{{id("minecraft:oak_planks"),8},{},{}}},1,id("minecraft:chest"),1},
   {R::Paper,"Paper",{{{id("minecraft:sugar_cane"),3},{},{}}},1,id("minecraft:paper"),3},
   {R::Bread,"Bread",{{{id("minecraft:wheat"),3},{},{}}},1,id("minecraft:bread"),1}
  }};
 }();
 return values;
}
}
std::size_t CraftingSystem::recipeCount() noexcept {return recipes().size();}
const CraftRecipeDefinition& CraftingSystem::recipeAt(std::size_t index) noexcept {
 static const CraftRecipeDefinition invalid{};
 return index<recipes().size()?recipes()[index]:invalid;
}
bool CraftingSystem::canCraft(const Inventory& inventory,CraftRecipe recipe) noexcept {
 const auto index=static_cast<std::size_t>(recipe);
 if(index>=recipes().size())return false;
 const auto& definition=recipes()[index];
 if(definition.output==kInvalidItem||definition.outputCount==0||definition.ingredientCount==0)return false;
 for(std::size_t i=0;i<definition.ingredientCount;++i){
  const auto& ingredient=definition.ingredients[i];
  if(ingredient.item==kInvalidItem||ingredient.count==0||
     inventory.countOf(ingredient.item)<ingredient.count)return false;
 }
 return true;
}
bool CraftingSystem::craft(Inventory& inventory,CraftRecipe recipe) noexcept {
 if(!canCraft(inventory,recipe))return false;
 const auto& definition=recipes()[static_cast<std::size_t>(recipe)];
 if(!inventory.add(definition.output,definition.outputCount))return false;
 for(std::size_t i=0;i<definition.ingredientCount;++i){
  const auto& ingredient=definition.ingredients[i];
  if(!inventory.remove(ingredient.item,ingredient.count))return false;
 }
 return true;
}
} // namespace voxelcraft
