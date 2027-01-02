#include "voxelcraft/item_catalog.hpp"
#include <array>
#include <cstring>
#include <string_view>
namespace voxelcraft {
namespace {
constexpr std::array<ItemDefinition, kVanillaItemCount> kItems{{
#include "item_catalog_data.inc"
}};
const ItemDefinition kInvalid{kInvalidItem, "", "", "", 0, 0, ItemRarity::Common, ItemCategory::Material, ItemNone};
}
const ItemRegistry& ItemRegistry::defaults() noexcept { static const ItemRegistry registry; return registry; }
std::size_t ItemRegistry::size() const noexcept { return kItems.size(); }
const ItemDefinition& ItemRegistry::at(std::size_t index) const noexcept { return index < kItems.size() ? kItems[index] : kInvalid; }
const ItemDefinition& ItemRegistry::get(ItemId id) const noexcept { return id < kItems.size() ? kItems[id] : kInvalid; }
ItemId ItemRegistry::find(const char* identifier) const noexcept {
    if (!identifier || !*identifier) return kInvalidItem;
    for (const auto& item : kItems) if (std::strcmp(item.identifier, identifier) == 0) return item.id;
    return kInvalidItem;
}

ToolType ItemRegistry::toolFor(ItemId id) const noexcept {
    const auto& item = get(id);
    const std::string_view name(item.identifier ? item.identifier : "");
    const auto ends = [&name](std::string_view suffix) {
        return name.size() >= suffix.size() &&
               name.substr(name.size() - suffix.size()) == suffix;
    };
    if (ends("_pickaxe")) return ToolType::Pickaxe;
    if (ends("_axe")) return ToolType::Axe;
    if (ends("_shovel")) return ToolType::Shovel;
    if (ends("_hoe")) return ToolType::Hoe;
    if (name == "minecraft:shears" || ends("_shears")) return ToolType::Shears;
    return ToolType::None;
}
EquipmentSlot ItemRegistry::equipmentSlotFor(ItemId id) const noexcept {
 const auto& item=get(id);const std::string_view name(item.identifier?item.identifier:"");
 const auto ends=[&name](std::string_view suffix){return name.size()>=suffix.size()&&name.substr(name.size()-suffix.size())==suffix;};
 if(name=="minecraft:shield")return EquipmentSlot::Offhand;
 if(ends("_helmet")||ends("_head")||ends("_skull")||name=="minecraft:carved_pumpkin")return EquipmentSlot::Head;
 if(ends("_chestplate")||name=="minecraft:elytra")return EquipmentSlot::Chest;
 if(ends("_leggings"))return EquipmentSlot::Legs;
 if(ends("_boots"))return EquipmentSlot::Feet;
 return EquipmentSlot::Invalid;
}
float ItemRegistry::miningSpeed(ItemId id) const noexcept {
 const auto& item=get(id);const std::string_view name(item.identifier?item.identifier:"");
 const auto ends=[&name](std::string_view suffix){return name.size()>=suffix.size()&&name.substr(name.size()-suffix.size())==suffix;};
 if(name=="minecraft:shears")return 15.0f;
 if(!(ends("_pickaxe")||ends("_axe")||ends("_shovel")||ends("_hoe")))return 1.0f;
 if(name.find("golden_")!=std::string_view::npos)return 12.0f;
 if(name.find("netherite_")!=std::string_view::npos)return 9.0f;
 if(name.find("diamond_")!=std::string_view::npos)return 8.0f;
 if(name.find("iron_")!=std::string_view::npos)return 6.0f;
 if(name.find("stone_")!=std::string_view::npos)return 4.0f;
 return 2.0f;
}
ItemCombatProfile ItemRegistry::combatProfile(ItemId id) const noexcept {
 const auto& item=get(id);const std::string_view name(item.identifier?item.identifier:"");
 const auto ends=[&name](std::string_view suffix){return name.size()>=suffix.size()&&name.substr(name.size()-suffix.size())==suffix;};
 ItemCombatProfile profile;
 profile.damage=attackDamage(id);
 if(ends("_sword")){profile.attackInterval=0.625f;profile.reach=3.0f;profile.knockback=3.0f;}
 else if(ends("_axe")){profile.attackInterval=1.0f;profile.reach=3.0f;profile.knockback=3.6f;}
 else if(name=="minecraft:trident"){profile.attackInterval=1.1f;profile.reach=3.5f;profile.knockback=3.8f;}
 else if(name=="minecraft:mace"){profile.attackInterval=1.0f;profile.reach=3.0f;profile.knockback=4.0f;}
 else if(ends("_pickaxe")||ends("_shovel")||ends("_hoe")||name=="minecraft:shears"){
  profile.attackInterval=0.75f;profile.reach=2.8f;profile.knockback=2.4f;
 }else{profile.attackInterval=0.5f;profile.reach=2.8f;profile.knockback=2.0f;}
 return profile;
}
int ItemRegistry::attackDamage(ItemId id) const noexcept {
 const auto& item=get(id);const std::string_view name(item.identifier?item.identifier:"");
 const auto ends=[&name](std::string_view suffix){return name.size()>=suffix.size()&&name.substr(name.size()-suffix.size())==suffix;};
 if(ends("_sword")){
  if(name.find("netherite_")!=std::string_view::npos)return 8;
  if(name.find("diamond_")!=std::string_view::npos)return 7;
  if(name.find("iron_")!=std::string_view::npos)return 6;
  if(name.find("stone_")!=std::string_view::npos)return 5;
  return 4;
 }
 if(ends("_axe")){
  if(name.find("netherite_")!=std::string_view::npos)return 10;
  if(name.find("diamond_")!=std::string_view::npos||name.find("iron_")!=std::string_view::npos||name.find("stone_")!=std::string_view::npos)return 9;
  return 7;
 }
 if(name=="minecraft:trident")return 9;
 if(name=="minecraft:mace")return 6;
 return 1;
}
BlockId blockForItem(ItemId id) noexcept {
    const auto& items=ItemRegistry::defaults();
    if(id==items.find("minecraft:stone"))return kStone;
    if(id==items.find("minecraft:dirt"))return kDirt;
    if(id==items.find("minecraft:grass_block"))return kGrass;
    if(id==items.find("minecraft:glass"))return kGlass;
    if(id==items.find("minecraft:glowstone"))return kGlowstone;
    if(id==items.find("minecraft:oak_log"))return kOakLog;
    if(id==items.find("minecraft:oak_leaves"))return kOakLeaves;
    if(id==items.find("minecraft:oak_planks"))return kOakPlanks;
    if(id==items.find("minecraft:sand"))return kSand;
    if(id==items.find("minecraft:coal_ore"))return kCoalOre;
    if(id==items.find("minecraft:gravel"))return kGravel;
    if(id==items.find("minecraft:snow_block"))return kSnowBlock;
    if(id==items.find("minecraft:ice"))return kIce;
    if(id==items.find("minecraft:spruce_log"))return kSpruceLog;
    if(id==items.find("minecraft:spruce_leaves"))return kSpruceLeaves;
    if(id==items.find("minecraft:iron_ore"))return kIronOre;
    if(id==items.find("minecraft:copper_ore"))return kCopperOre;
    if(id==items.find("minecraft:cactus"))return kCactus;
    return kAir;
}
ItemId itemForBlock(BlockId id) noexcept {
    const auto& items=ItemRegistry::defaults();
    switch(id){
    case kStone:return items.find("minecraft:stone");
    case kDirt:return items.find("minecraft:dirt");
    case kGrass:return items.find("minecraft:grass_block");
    case kGlass:return items.find("minecraft:glass");
    case kGlowstone:return items.find("minecraft:glowstone");
    case kOakLog:return items.find("minecraft:oak_log");
    case kOakLeaves:return items.find("minecraft:oak_leaves");
    case kOakPlanks:return items.find("minecraft:oak_planks");
    case kSand:return items.find("minecraft:sand");
    case kCoalOre:return items.find("minecraft:coal_ore");
    case kGravel:return items.find("minecraft:gravel");
    case kSnowBlock:return items.find("minecraft:snow_block");
    case kIce:return items.find("minecraft:ice");
    case kSpruceLog:return items.find("minecraft:spruce_log");
    case kSpruceLeaves:return items.find("minecraft:spruce_leaves");
    case kIronOre:return items.find("minecraft:iron_ore");
    case kCopperOre:return items.find("minecraft:copper_ore");
    case kCactus:return items.find("minecraft:cactus");
    default:return kInvalidItem;
    }
}
ItemId dropForBlock(BlockId id) noexcept {
    const auto& items=ItemRegistry::defaults();
    switch(id){
    case kStone:return items.find("minecraft:cobblestone");
    case kDirt:return items.find("minecraft:dirt");
    case kGrass:return items.find("minecraft:dirt");
    case kGlowstone:return items.find("minecraft:glowstone_dust");
    case kOakLog:return items.find("minecraft:oak_log");
    case kOakPlanks:return items.find("minecraft:oak_planks");
    case kSand:return items.find("minecraft:sand");
    case kCoalOre:return items.find("minecraft:coal");
    case kGravel:return items.find("minecraft:gravel");
    case kSnowBlock:return items.find("minecraft:snow_block");
    case kSpruceLog:return items.find("minecraft:spruce_log");
    case kIronOre:return items.find("minecraft:raw_iron");
    case kCopperOre:return items.find("minecraft:raw_copper");
    case kCactus:return items.find("minecraft:cactus");
    case kGlass:case kOakLeaves:case kSpruceLeaves:case kIce:case kWater:case kAir:default:return kInvalidItem;
    }
}
} // namespace voxelcraft
