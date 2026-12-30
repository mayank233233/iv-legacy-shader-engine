#pragma once
#include "voxelcraft/block.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
namespace voxelcraft {
constexpr std::size_t kInventorySlots=36,kHotbarSlots=9;
constexpr std::uint16_t kMaximumStack=64;
struct InventorySlot{BlockId block=kAir;std::uint16_t count=0;bool empty()const noexcept{return block==kAir||count==0;}};
class Inventory{
public:
 bool add(BlockId item,std::uint16_t count=1) noexcept;
 bool remove(BlockId item,std::uint16_t count=1) noexcept;
 std::uint32_t countOf(BlockId item)const noexcept;
 bool consumeSelected(std::uint16_t count=1) noexcept;
 bool selectHotbar(std::size_t slot) noexcept;
 void cycleHotbar(int direction) noexcept;
 void seedSandboxKit() noexcept;
 bool restoreSlot(std::size_t index,BlockId item,std::uint16_t count) noexcept;
 bool swapSlots(std::size_t first,std::size_t second) noexcept;
 bool restoreSelection(std::size_t index) noexcept;
 void clear() noexcept;
 std::size_t selectedSlot()const noexcept{return selected_;}
 const InventorySlot& selected()const noexcept{return slots_[selected_];}
 const InventorySlot& slot(std::size_t index)const noexcept;
 const std::array<InventorySlot,kInventorySlots>& slots()const noexcept{return slots_;}
private:std::array<InventorySlot,kInventorySlots> slots_{};std::size_t selected_=0;
};
} // namespace voxelcraft
