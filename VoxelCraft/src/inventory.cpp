#include "voxelcraft/inventory.hpp"
#include <algorithm>
namespace voxelcraft {
bool Inventory::add(BlockId id,std::uint16_t count) noexcept{
    if(id==kAir||count==0)return count==0;
    std::uint32_t capacity=0;
    for(const auto& slot:slots_){
        if(slot.block==id)capacity+=kMaximumStack-slot.count;
        else if(slot.empty())capacity+=kMaximumStack;
    }
    if(capacity<count)return false;
    std::uint16_t left=count;
    for(auto& slot:slots_){
        if(slot.block!=id||slot.count>=kMaximumStack)continue;
        const auto moved=std::min<std::uint16_t>(static_cast<std::uint16_t>(kMaximumStack-slot.count),left);
        slot.count=static_cast<std::uint16_t>(slot.count+moved);
        left=static_cast<std::uint16_t>(left-moved);
        if(left==0)return true;
    }
    for(auto& slot:slots_){
        if(!slot.empty())continue;
        const auto moved=std::min<std::uint16_t>(kMaximumStack,left);
        slot.block=id;slot.count=moved;
        left=static_cast<std::uint16_t>(left-moved);
        if(left==0)return true;
    }
    return false;
}
bool Inventory::consumeSelected(std::uint16_t count) noexcept{
    auto& slot=slots_[selected_];
    if(count==0)return true;
    if(slot.empty()||slot.count<count)return false;
    slot.count=static_cast<std::uint16_t>(slot.count-count);
    if(slot.count==0)slot.block=kAir;
    return true;
}
bool Inventory::selectHotbar(std::size_t index) noexcept{
    if(index>=kHotbarSlots)return false;
    selected_=index;
    return true;
}
void Inventory::cycleHotbar(int direction) noexcept{
    const int delta=direction<0?-1:1;
    selected_=static_cast<std::size_t>((static_cast<int>(selected_)+delta+9)%9);
}
void Inventory::seedSandboxKit() noexcept{
    for(std::size_t i=0;i<5;++i){slots_[i].block=static_cast<BlockId>(i+1);slots_[i].count=64;}
}
const InventorySlot& Inventory::slot(std::size_t index)const noexcept{
    static const InventorySlot empty{};
    return index<slots_.size()?slots_[index]:empty;
}
} // namespace voxelcraft
