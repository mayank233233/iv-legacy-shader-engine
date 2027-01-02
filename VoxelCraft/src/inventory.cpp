#include "voxelcraft/inventory.hpp"
#include <algorithm>
#include <string>
namespace voxelcraft {
namespace {
std::uint16_t stackLimit(ItemId id) noexcept {
    const auto& def=ItemRegistry::defaults().get(id);
    return def.id==kInvalidItem?0:def.maxStackSize;
}
}
std::uint16_t Inventory::addUpTo(ItemId id,std::uint16_t count) noexcept {
    const std::uint16_t limit=stackLimit(id);
    if(id==kInvalidItem||limit==0||count==0)return 0;
    std::uint16_t left=count;
    for(auto& s:slots_)if(s.item==id&&s.damage==0&&s.count<limit){
        const auto moved=std::min<std::uint16_t>(static_cast<std::uint16_t>(limit-s.count),left);
        s.count=static_cast<std::uint16_t>(s.count+moved);
        left=static_cast<std::uint16_t>(left-moved);
        if(!left)return count;
    }
    for(auto& s:slots_)if(s.empty()){
        const auto moved=std::min<std::uint16_t>(limit,left);
        s.item=id;s.count=moved;s.damage=0;left=static_cast<std::uint16_t>(left-moved);
        if(!left)return count;
    }
    return static_cast<std::uint16_t>(count-left);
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
    if(def.id==kInvalidItem||count>def.maxStackSize||(damage!=0&&(def.maxDamage==0||damage>=def.maxDamage||count!=1)))return false;
    slots_[i]={id,count,damage};return true;
}
bool Inventory::swapSlots(std::size_t a,std::size_t b) noexcept {if(a>=kInventorySlots||b>=kInventorySlots)return false;if(a!=b)std::swap(slots_[a],slots_[b]);return true;}
bool Inventory::moveOrMergeSlots(std::size_t source,std::size_t destination) noexcept {
 if(source>=kInventorySlots||destination>=kInventorySlots||source==destination||slots_[source].empty())return false;
 auto& from=slots_[source];auto& to=slots_[destination];
 if(to.empty()){to=from;from={};return true;}
 if(from.item==to.item&&from.damage==0&&to.damage==0){
  const std::uint16_t limit=stackLimit(from.item);
  if(to.count>=limit)return false;
  const std::uint16_t moved=std::min<std::uint16_t>(from.count,static_cast<std::uint16_t>(limit-to.count));
  if(!moved)return false;
  to.count=static_cast<std::uint16_t>(to.count+moved);
  from.count=static_cast<std::uint16_t>(from.count-moved);
  if(from.count==0)from={};
  return true;
 }
 std::swap(from,to);return true;
}
bool Inventory::splitStack(std::size_t source,std::size_t destination) noexcept {
 if(source>=kInventorySlots||destination>=kInventorySlots||source==destination||
    slots_[source].empty()||!slots_[destination].empty()||slots_[source].count<2||slots_[source].damage!=0)return false;
 const std::uint16_t moved=static_cast<std::uint16_t>((slots_[source].count+1U)/2U);
 slots_[destination]={slots_[source].item,moved,0};
 slots_[source].count=static_cast<std::uint16_t>(slots_[source].count-moved);
 return true;
}
namespace {
std::size_t equipmentIndex(EquipmentSlot slot) noexcept {
    return static_cast<std::size_t>(slot);
}
std::uint8_t armorValue(ItemId id,EquipmentSlot slot) noexcept {
    const auto& def=ItemRegistry::defaults().get(id);
    const std::string name=def.identifier?def.identifier:"";
    const bool leather=name.find("leather_")!=std::string::npos;
    const bool copper=name.find("copper_")!=std::string::npos;
    const bool golden=name.find("golden_")!=std::string::npos;
    const bool chainmail=name.find("chainmail_")!=std::string::npos;
    const bool iron=name.find("iron_")!=std::string::npos;
    const bool diamond=name.find("diamond_")!=std::string::npos||name.find("netherite_")!=std::string::npos;
    switch(slot){
    case EquipmentSlot::Head:
        if(name=="minecraft:turtle_helmet")return 2;
        if(leather)return 1;
        if(copper||golden||chainmail||iron)return 2;
        if(diamond)return 3;
        break;
    case EquipmentSlot::Chest:
        if(leather)return 3;
        if(copper)return 4;
        if(golden||chainmail)return 5;
        if(iron)return 6;
        if(diamond)return 8;
        break;
    case EquipmentSlot::Legs:
        if(leather)return 2;
        if(copper||golden)return 3;
        if(chainmail)return 4;
        if(iron)return 5;
        if(diamond)return 6;
        break;
    case EquipmentSlot::Feet:
        if(leather||copper||golden||chainmail)return 1;
        if(iron)return 2;
        if(diamond)return 3;
        break;
    default:break;
    }
    return 0;
}
float armorToughnessValue(ItemId id) noexcept {
    const auto& def=ItemRegistry::defaults().get(id);
    const std::string name=def.identifier?def.identifier:"";
    if(name.find("netherite_")!=std::string::npos)return 3.0f;
    if(name.find("diamond_")!=std::string::npos)return 2.0f;
    return 0.0f;
}
}
bool Inventory::equipFromSlot(std::size_t index,EquipmentSlot slot) noexcept {
    const std::size_t target=equipmentIndex(slot);
    if(index>=kInventorySlots||target>=equipment_.size())return false;
    const auto& source=slots_[index];
    if(source.empty()||source.count!=1||ItemRegistry::defaults().equipmentSlotFor(source.item)!=slot)return false;
    std::swap(slots_[index],equipment_[target]);return true;
}
bool Inventory::unequipToSlot(EquipmentSlot slot,std::size_t index) noexcept {
    const std::size_t source=equipmentIndex(slot);
    if(index>=kInventorySlots||source>=equipment_.size()||!slots_[index].empty()||equipment_[source].empty())return false;
    slots_[index]=equipment_[source];equipment_[source]={};return true;
}
bool Inventory::restoreEquipmentSlot(EquipmentSlot slot,ItemId id,std::uint16_t count,std::uint16_t damage) noexcept {
    const std::size_t index=equipmentIndex(slot);
    if(index>=equipment_.size())return false;
    if(count==0){if(id!=kInvalidItem||damage!=0)return false;equipment_[index]={};return true;}
    const auto& def=ItemRegistry::defaults().get(id);
    if(def.id==kInvalidItem||count!=1||ItemRegistry::defaults().equipmentSlotFor(id)!=slot||
       (damage!=0&&(def.maxDamage==0||damage>=def.maxDamage)))return false;
    equipment_[index]={id,count,damage};return true;
}
bool Inventory::damageEquipment(EquipmentSlot slot,std::uint16_t amount) noexcept {
    const std::size_t index=equipmentIndex(slot);
    if(index>=equipment_.size()||amount==0)return false;
    auto& item=equipment_[index];if(item.empty())return false;
    const auto maximum=ItemRegistry::defaults().get(item.item).maxDamage;
    if(maximum==0||item.damage>=maximum)return false;
    const std::uint32_t next=static_cast<std::uint32_t>(item.damage)+amount;
    if(next>=maximum)item={};else item.damage=static_cast<std::uint16_t>(next);
    return true;
}
const InventorySlot& Inventory::equipment(EquipmentSlot slot) const noexcept {
    static const InventorySlot empty{};const std::size_t index=equipmentIndex(slot);
    return index<equipment_.size()?equipment_[index]:empty;
}
std::uint8_t Inventory::armorPoints() const noexcept {
    unsigned total=0;
    for(EquipmentSlot slot:{EquipmentSlot::Head,EquipmentSlot::Chest,EquipmentSlot::Legs,EquipmentSlot::Feet}){
        const auto& item=equipment(slot);if(!item.empty())total+=armorValue(item.item,slot);
    }
    return static_cast<std::uint8_t>(std::min(20U,total));
}
float Inventory::armorToughness() const noexcept {
    float total=0.0f;
    for(EquipmentSlot slot:{EquipmentSlot::Head,EquipmentSlot::Chest,EquipmentSlot::Legs,EquipmentSlot::Feet}){
        const auto& item=equipment(slot);if(!item.empty())total+=armorToughnessValue(item.item);
    }
    return total;
}
bool Inventory::restoreSelection(std::size_t i) noexcept {if(i>=kHotbarSlots)return false;selected_=i;return true;}
void Inventory::clear() noexcept {slots_={};equipment_={};selected_=0;}
const InventorySlot& Inventory::slot(std::size_t i) const noexcept {static const InventorySlot empty{};return i<slots_.size()?slots_[i]:empty;}

bool InventoryCursor::leftClick(Inventory& inventory,std::size_t index) noexcept {
    if(index>=kInventorySlots)return false;
    const InventorySlot target=inventory.slot(index);
    if(held_.empty()){
        if(target.empty())return false;
        held_=target;
        return inventory.restoreSlot(index,kInvalidItem,0);
    }
    if(target.empty()){
        if(!inventory.restoreSlot(index,held_.item,held_.count,held_.damage))return false;
        held_={};
        return true;
    }
    if(target.item==held_.item&&target.damage==0&&held_.damage==0){
        const auto limit=ItemRegistry::defaults().get(held_.item).maxStackSize;
        if(target.count>=limit)return false;
        const auto moved=std::min<std::uint16_t>(held_.count,static_cast<std::uint16_t>(limit-target.count));
        if(!moved)return false;
        if(!inventory.restoreSlot(index,target.item,static_cast<std::uint16_t>(target.count+moved),target.damage))return false;
        held_.count=static_cast<std::uint16_t>(held_.count-moved);
        if(!held_.count)held_={};
        return true;
    }
    if(!inventory.restoreSlot(index,held_.item,held_.count,held_.damage))return false;
    held_=target;
    return true;
}
bool InventoryCursor::rightClick(Inventory& inventory,std::size_t index) noexcept {
    if(index>=kInventorySlots)return false;
    const InventorySlot target=inventory.slot(index);
    if(held_.empty()){
        if(target.empty())return false;
        const std::uint16_t take=static_cast<std::uint16_t>((target.count+1U)/2U);
        if(!inventory.restoreSlot(index,target.item,static_cast<std::uint16_t>(target.count-take),target.damage))return false;
        held_={target.item,take,target.damage};
        return true;
    }
    if(target.empty()){
        if(!inventory.restoreSlot(index,held_.item,1,held_.damage))return false;
        if(--held_.count==0)held_={};
        return true;
    }
    if(target.item!=held_.item||target.damage!=0||held_.damage!=0)return false;
    const auto limit=ItemRegistry::defaults().get(held_.item).maxStackSize;
    if(target.count>=limit)return false;
    if(!inventory.restoreSlot(index,target.item,static_cast<std::uint16_t>(target.count+1U),target.damage))return false;
    if(--held_.count==0)held_={};
    return true;
}
bool InventoryCursor::clickEquipment(Inventory& inventory,EquipmentSlot slot) noexcept {
    std::size_t temporary=kInventorySlots;
    for(std::size_t i=0;i<kInventorySlots;++i)
        if(inventory.slot(i).empty()){temporary=i;break;}
    if(temporary==kInventorySlots)return false;
    if(held_.empty()){
        if(!inventory.unequipToSlot(slot,temporary))return false;
        held_=inventory.slot(temporary);
        return inventory.restoreSlot(temporary,kInvalidItem,0);
    }
    if(held_.count!=1||ItemRegistry::defaults().equipmentSlotFor(held_.item)!=slot)return false;
    if(!inventory.restoreSlot(temporary,held_.item,held_.count,held_.damage))return false;
    if(!inventory.equipFromSlot(temporary,slot)){
        inventory.restoreSlot(temporary,kInvalidItem,0);
        return false;
    }
    held_=inventory.slot(temporary);
    return inventory.restoreSlot(temporary,kInvalidItem,0);
}
bool InventoryCursor::returnToInventory(Inventory& inventory) noexcept {
    if(held_.empty())return true;
    if(held_.damage!=0){
        for(std::size_t i=0;i<kInventorySlots;++i){
            if(!inventory.slot(i).empty())continue;
            if(!inventory.restoreSlot(i,held_.item,held_.count,held_.damage))return false;
            held_={};
            return true;
        }
        return false;
    }
    const auto moved=inventory.addUpTo(held_.item,held_.count);
    if(moved==0)return false;
    held_.count=static_cast<std::uint16_t>(held_.count-moved);
    if(!held_.count)held_={};
    return held_.empty();
}
} // namespace voxelcraft
