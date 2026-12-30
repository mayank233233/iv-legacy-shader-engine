#include "voxelcraft/inventory.hpp"
#include <algorithm>
namespace voxelcraft {
namespace {
std::uint16_t stackLimit(ItemId id) noexcept {
    const auto& def=ItemRegistry::defaults().get(id);
    return def.id==kInvalidItem?0:def.maxStackSize;
}
}
bool Inventory::add(ItemId id,std::uint16_t count) noexcept {
    if(count==0)return true;
    const std::uint16_t limit=stackLimit(id);
    if(id==kInvalidItem||limit==0)return false;
    std::uint32_t capacity=0;
    for(const auto& s:slots_) {
        if(s.item==id&&s.damage==0)capacity+=limit-s.count;
        else if(s.empty())capacity+=limit;
    }
    if(capacity<count)return false;
    std::uint16_t left=count;
    for(auto& s:slots_)if(s.item==id&&s.damage==0&&s.count<limit) {
        const auto moved=std::min<std::uint16_t>(static_cast<std::uint16_t>(limit-s.count),left);
        s.count=static_cast<std::uint16_t>(s.count+moved);
        left=static_cast<std::uint16_t>(left-moved);
        if(!left)return true;
    }
    for(auto& s:slots_)if(s.empty()) {
        const auto moved=std::min<std::uint16_t>(limit,left);
        s.item=id;s.count=moved;s.damage=0;left=static_cast<std::uint16_t>(left-moved);
        if(!left)return true;
    }
    return false;
}
std::uint32_t Inventory::countOf(ItemId id) const noexcept {
    std::uint32_t n=0;for(const auto& s:slots_)if(s.item==id)n+=s.count;return n;
}
bool Inventory::remove(ItemId id,std::uint16_t count) noexcept {
    if(count==0)return true;
    if(id==kInvalidItem||countOf(id)<count)return false;
    std::uint16_t left=count;
    for(auto& s:slots_)if(s.item==id) {
        const auto moved=std::min(s.count,left);
        s.count=static_cast<std::uint16_t>(s.count-moved);
        left=static_cast<std::uint16_t>(left-moved);
        if(!s.count)s={};
        if(!left)return true;
    }
    return false;
}
bool Inventory::consumeSelected(std::uint16_t n) noexcept {
    auto& s=slots_[selected_];if(!n)return true;if(s.empty()||s.count<n)return false;
    s.count=static_cast<std::uint16_t>(s.count-n);if(!s.count)s={};return true;
}
bool Inventory::damageSelected(std::uint16_t amount) noexcept {
    auto& s=slots_[selected_];
    if(s.empty()||amount==0)return false;
    const auto maximum=ItemRegistry::defaults().get(s.item).maxDamage;
    if(maximum==0||s.damage>=maximum)return false;
    const std::uint32_t next=static_cast<std::uint32_t>(s.damage)+amount;
    if(next>=maximum)s={};
    else s.damage=static_cast<std::uint16_t>(next);
    return true;
}
bool Inventory::selectHotbar(std::size_t i) noexcept {if(i>=kHotbarSlots)return false;selected_=i;return true;}
void Inventory::cycleHotbar(int d) noexcept {const int n=d<0?-1:1;selected_=static_cast<std::size_t>((static_cast<int>(selected_)+n+9)%9);}
void Inventory::seedSandboxKit() noexcept {
    clear();const BlockId blocks[]={kStone,kDirt,kGrass,kOakLog,kOakPlanks};
    for(std::size_t i=0;i<5;++i){slots_[i].item=itemForBlock(blocks[i]);slots_[i].count=64;}
}
bool Inventory::restoreSlot(std::size_t i,ItemId id,std::uint16_t count,std::uint16_t damage) noexcept {
    if(i>=kInventorySlots)return false;
    if(count==0){if(id!=kInvalidItem||damage!=0)return false;slots_[i]={};return true;}
    const auto& def=ItemRegistry::defaults().get(id);
    if(def.id==kInvalidItem||count>def.maxStackSize||damage>def.maxDamage||
       (damage!=0&&(def.maxDamage==0||count!=1)))return false;
    slots_[i]={id,count,damage};return true;
}
bool Inventory::swapSlots(std::size_t a,std::size_t b) noexcept {if(a>=kInventorySlots||b>=kInventorySlots)return false;if(a!=b)std::swap(slots_[a],slots_[b]);return true;}
bool Inventory::restoreSelection(std::size_t i) noexcept {if(i>=kHotbarSlots)return false;selected_=i;return true;}
void Inventory::clear() noexcept {slots_={};selected_=0;}
const InventorySlot& Inventory::slot(std::size_t i) const noexcept {static const InventorySlot empty{};return i<slots_.size()?slots_[i]:empty;}
} // namespace voxelcraft
