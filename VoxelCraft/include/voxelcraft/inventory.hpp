#pragma once
#include "voxelcraft/item_catalog.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
namespace voxelcraft {
constexpr std::size_t kInventorySlots=36,kHotbarSlots=9;
struct InventorySlot {
    ItemId item=kInvalidItem;
    std::uint16_t count=0;
    std::uint16_t damage=0;
    bool empty() const noexcept { return item==kInvalidItem || count==0; }
};
class Inventory {
public:
    bool add(ItemId item,std::uint16_t count=1) noexcept;
    std::uint16_t addUpTo(ItemId item,std::uint16_t count) noexcept;
    bool remove(ItemId item,std::uint16_t count=1) noexcept;
    std::uint32_t countOf(ItemId item) const noexcept;
    bool consumeSelected(std::uint16_t count=1) noexcept;
    bool damageSelected(std::uint16_t amount=1) noexcept;
    bool selectHotbar(std::size_t slot) noexcept;
    void cycleHotbar(int direction) noexcept;
    void seedSandboxKit() noexcept;
    bool restoreSlot(std::size_t index,ItemId item,std::uint16_t count,std::uint16_t damage=0) noexcept;
    bool swapSlots(std::size_t first,std::size_t second) noexcept;
    bool moveOrMergeSlots(std::size_t source,std::size_t destination) noexcept;
    bool splitStack(std::size_t source,std::size_t destination) noexcept;
    bool equipFromSlot(std::size_t inventoryIndex,EquipmentSlot slot) noexcept;
    bool unequipToSlot(EquipmentSlot slot,std::size_t inventoryIndex) noexcept;
    bool restoreEquipmentSlot(EquipmentSlot slot,ItemId item,std::uint16_t count,std::uint16_t damage=0) noexcept;
    bool damageEquipment(EquipmentSlot slot,std::uint16_t amount=1) noexcept;
    const InventorySlot& equipment(EquipmentSlot slot) const noexcept;
    std::uint8_t armorPoints() const noexcept;
    float armorToughness() const noexcept;
    bool restoreSelection(std::size_t index) noexcept;
    void clear() noexcept;
    std::size_t selectedSlot() const noexcept { return selected_; }
    const InventorySlot& selected() const noexcept { return slots_[selected_]; }
    const InventorySlot& slot(std::size_t index) const noexcept;
    const std::array<InventorySlot,kInventorySlots>& slots() const noexcept { return slots_; }
private:
    std::array<InventorySlot,kInventorySlots> slots_{};
    std::array<InventorySlot,5> equipment_{};
    std::size_t selected_=0;
};

class InventoryCursor {
public:
    bool leftClick(Inventory& inventory,std::size_t slot) noexcept;
    bool rightClick(Inventory& inventory,std::size_t slot) noexcept;
    bool clickEquipment(Inventory& inventory,EquipmentSlot slot) noexcept;
    bool returnToInventory(Inventory& inventory) noexcept;
    const InventorySlot& held() const noexcept { return held_; }
    bool empty() const noexcept { return held_.empty(); }
private:
    InventorySlot held_{};
};
} // namespace voxelcraft
