#pragma once
#include <cstddef>
#include <cstdint>
#include "voxelcraft/block.hpp"
namespace voxelcraft {
using ItemId = std::uint16_t;
constexpr ItemId kInvalidItem = 0xffffu;
constexpr std::size_t kVanillaItemCount = 1686;
enum class EquipmentSlot : std::uint8_t { Head, Chest, Legs, Feet, Offhand, Invalid };
enum class ItemRarity : std::uint8_t { Common, Uncommon, Rare, Epic };
enum class ItemCategory : std::uint8_t { Block, Food, Equipment, Tool, SpawnEgg, Consumable, Material };
enum ItemFlags : std::uint16_t {
    ItemNone = 0,
    ItemBlock = 1u << 0,
    ItemFood = 1u << 1,
    ItemConsumable = 1u << 2,
    ItemTool = 1u << 3,
    ItemWeapon = 1u << 4,
    ItemEquipment = 1u << 5,
    ItemSpawnEgg = 1u << 6,
    ItemPotion = 1u << 7,
    ItemProjectile = 1u << 8
};
struct ItemCombatProfile { int damage=1; float attackInterval=0.5f; float reach=3.0f; float knockback=2.0f; };
struct ItemDefinition {
    ItemId id;
    const char* identifier;
    const char* displayName;
    const char* translationKey;
    std::uint8_t maxStackSize;
    std::uint16_t maxDamage;
    ItemRarity rarity;
    ItemCategory category;
    std::uint16_t flags;
    bool hasFlag(ItemFlags flag) const noexcept { return (flags & static_cast<std::uint16_t>(flag)) != 0; }
};
class ItemRegistry {
public:
    static const ItemRegistry& defaults() noexcept;
    std::size_t size() const noexcept;
    const ItemDefinition& at(std::size_t index) const noexcept;
    const ItemDefinition& get(ItemId id) const noexcept;
    ItemId find(const char* namespacedIdentifier) const noexcept;
    ToolType toolFor(ItemId id) const noexcept;
 int attackDamage(ItemId id) const noexcept;
 ItemCombatProfile combatProfile(ItemId id) const noexcept;
 float miningSpeed(ItemId id) const noexcept;
 EquipmentSlot equipmentSlotFor(ItemId id) const noexcept;
private:
    ItemRegistry() = default;
};
BlockId blockForItem(ItemId id) noexcept;
ItemId itemForBlock(BlockId id) noexcept;
ItemId dropForBlock(BlockId id) noexcept;
} // namespace voxelcraft
