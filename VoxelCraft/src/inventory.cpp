#include "voxelcraft/inventory.hpp"
#include <algorithm>
namespace voxelcraft {
bool Inventory::add(BlockId id,std::uint16_t count) noexcept{
 if(id==kAir||count==0)return count==0;std::uint16_t left=count;
 for(auto& s:slots_)if(s.block==id&&s.count<kMaximumStack){
  const auto moved=std::min<std::uint16_t>(static_cast<std::uint16_t>(kMaximumStack-s.count),left);
  s.count=static_cast<std::uint16_t>(s.count+moved);left=static_cast<std::uint16_t>(left-moved);if(!left)return true;
 }
 for(auto& s:slots_)if(s.empty()){
  const auto moved=std::min<std::uint16_t>(kMaximumStack,left);s.block=id;s.count=moved;
  left=static_cast<std::uint16_t>(left-moved);if(!left)return true;
 }
 return false;
}
bool Inventory::consumeSelected(std::uint16_t n) noexcept{
 auto& s=slots_[selected_];if(!n)return true;if(s.empty()||s.count<n)return false;
 s.count=static_cast<std::uint16_t>(s.count-n);if(!s.count)s.block=kAir;return true;
}
bool Inventory::selectHotbar(std::size_t i) noexcept{if(i>=kHotbarSlots)return false;selected_=i;return true;}
void Inventory::cycleHotbar(int d) noexcept{const int n=d<0?-1:1;selected_=static_cast<std::size_t>((static_cast<int>(selected_)+n+9)%9);}
void Inventory::seedSandboxKit() noexcept{for(std::size_t i=0;i<5;++i){slots_[i].block=static_cast<BlockId>(i+1);slots_[i].count=64;}}
const InventorySlot& Inventory::slot(std::size_t i)const noexcept{static const InventorySlot empty{};return i<slots_.size()?slots_[i]:empty;}
} // namespace voxelcraft
