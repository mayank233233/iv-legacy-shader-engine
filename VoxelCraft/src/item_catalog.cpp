#include "voxelcraft/item_catalog.hpp"
#include <array>
#include <cstring>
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
} // namespace voxelcraft
