#pragma once
#include "voxelcraft/inventory.hpp"
#include <array>
#include <cstddef>
#include <cstdint>

namespace voxelcraft {
enum class CraftRecipe:std::uint8_t {
 OakPlanks=0,Sticks,CraftingTable,Torch,Chest,Paper,Bread,Count
};
struct RecipeIngredient {
 ItemId item=kInvalidItem;
 std::uint16_t count=0;
};
struct CraftRecipeDefinition {
 CraftRecipe id=CraftRecipe::OakPlanks;
 const char* name="";
 std::array<RecipeIngredient,3> ingredients{};
 std::uint8_t ingredientCount=0;
 ItemId output=kInvalidItem;
 std::uint16_t outputCount=0;
};
class CraftingSystem {
public:
 static std::size_t recipeCount() noexcept;
 static const CraftRecipeDefinition& recipeAt(std::size_t index) noexcept;
 static bool canCraft(const Inventory& inventory,CraftRecipe recipe) noexcept;
 static bool craft(Inventory& inventory,CraftRecipe recipe) noexcept;
};
} // namespace voxelcraft
