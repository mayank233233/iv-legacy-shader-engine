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
BlockId blockForItem(ItemId id) noexcept {
    switch (id) {
    case 1398: return kStone;
    case 491: return kDirt;
    case 621: return kGrass;
    case 584: return kGlass;
    case 594: return kGlowstone;
    case 975: return kOakLog;
    case 974: return kOakLeaves;
    case 976: return kOakPlanks;
    case 1294: return kSand;
    case 292: return kCoalOre;
    case 1355: return kSnow;
    case 210: return kCactus;
    case 1384: return kSpruceLog;
    case 1383: return kSpruceLeaves;
    default: return kAir;
    }
}
ItemId itemForBlock(BlockId id) noexcept {
    switch (id) {
    case kStone: return 1398;
    case kDirt: return 491;
    case kGrass: return 621;
    case kGlass: return 584;
    case kGlowstone: return 594;
    case kOakLog: return 975;
    case kOakLeaves: return 974;
    case kOakPlanks: return 976;
    case kSand: return 1294;
    case kCoalOre: return 292;
    case kSnow: return 1355;
    case kCactus: return 210;
    case kSpruceLog: return 1384;
    case kSpruceLeaves: return 1383;
    default: return kInvalidItem;
    }
}
} // namespace voxelcraft
