#include "voxelcraft/survival.hpp"
#include "voxelcraft/item_catalog.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace voxelcraft {
namespace {
int foodPoints(const char* id) noexcept {
 struct Food {const char* id;int points;};
 static constexpr Food foods[]={
  {"minecraft:apple",4},{"minecraft:golden_apple",4},{"minecraft:enchanted_golden_apple",4},
  {"minecraft:golden_carrot",6},
  {"minecraft:bread",5},{"minecraft:carrot",3},{"minecraft:potato",1},{"minecraft:baked_potato",5},
  {"minecraft:beetroot",1},{"minecraft:melon_slice",2},{"minecraft:sweet_berries",2},
  {"minecraft:glow_berries",2},{"minecraft:dried_kelp",1},{"minecraft:cookie",2},
  {"minecraft:pumpkin_pie",8},{"minecraft:cooked_beef",8},{"minecraft:cooked_porkchop",8},
  {"minecraft:cooked_mutton",6},{"minecraft:cooked_chicken",6},{"minecraft:cooked_rabbit",5},
  {"minecraft:cooked_cod",5},{"minecraft:cooked_salmon",6},{"minecraft:beef",3},
  {"minecraft:porkchop",3},{"minecraft:mutton",2},{"minecraft:chicken",2},
  {"minecraft:rabbit",3},{"minecraft:cod",2},{"minecraft:salmon",2},
  {"minecraft:tropical_fish",1},{"minecraft:pufferfish",1},{"minecraft:rotten_flesh",4},
  {"minecraft:spider_eye",2},{"minecraft:poisonous_potato",2},{"minecraft:chorus_fruit",4},
  {"minecraft:honey_bottle",6},{"minecraft:mushroom_stew",6},{"minecraft:rabbit_stew",10},
  {"minecraft:beetroot_soup",6},{"minecraft:suspicious_stew",6}
 };
 for(const auto& food:foods)if(std::strcmp(id,food.id)==0)return food.points;
 return 0;
}
}
void SurvivalSystem::update(SurvivalState& s,float dt,bool moving)noexcept{
 if(s.creative||!s.alive()||dt<=0.0f)return;
 dt=std::min(dt,1.0f);
 s.hungerTimer+=dt;s.healthTimer+=dt;
 const float hungerInterval=moving?28.0f:55.0f;
 while(s.hungerTimer>=hungerInterval){s.hungerTimer-=hungerInterval;if(s.hunger>0)--s.hunger;}
 if(s.hunger>=18&&s.health<20&&s.healthTimer>=8.0f){s.healthTimer=0.0f;++s.health;}
 else if(s.hunger==0&&s.health>0&&s.healthTimer>=4.0f){s.healthTimer=0.0f;--s.health;}
}
void SurvivalSystem::damage(SurvivalState& s,int amount,Inventory* inventory,bool shieldBlocking,bool incomingFromFront)noexcept{
 if(s.creative||amount<=0||!s.alive())return;
 if(inventory&&shieldBlocking&&incomingFromFront&&
    inventory->equipment(EquipmentSlot::Offhand).item==ItemRegistry::defaults().find("minecraft:shield")){
  inventory->damageEquipment(EquipmentSlot::Offhand,static_cast<std::uint16_t>(std::min(amount,65535)));
  return;
 }
 int applied=amount;
 if(inventory){
  const float armor=static_cast<float>(inventory->armorPoints());
  if(armor>0.0f){
   const float effective=std::min(20.0f,std::max(armor/5.0f,armor-static_cast<float>(amount)/2.0f));
   applied=std::max(1,static_cast<int>(std::ceil(static_cast<float>(amount)*(1.0f-effective/25.0f))));
   for(EquipmentSlot slot:{EquipmentSlot::Head,EquipmentSlot::Chest,EquipmentSlot::Legs,EquipmentSlot::Feet})
    inventory->damageEquipment(slot,1);
  }
 }
 s.health=std::max(0,s.health-applied);
}
bool SurvivalSystem::eatSelectedFood(SurvivalState& s,Inventory& inv)noexcept{
 if(s.creative||s.hunger>=20||!s.alive())return false;
 const InventorySlot slot=inv.selected();if(slot.empty())return false;
 const auto& def=ItemRegistry::defaults().get(slot.item);
 if(!def.hasFlag(ItemFood))return false;
 const int nutrition=foodPoints(def.identifier);
 if(nutrition<=0)return false;
 ItemId container=kInvalidItem;
 if(std::strcmp(def.identifier,"minecraft:mushroom_stew")==0||
    std::strcmp(def.identifier,"minecraft:rabbit_stew")==0||
    std::strcmp(def.identifier,"minecraft:beetroot_soup")==0||
    std::strcmp(def.identifier,"minecraft:suspicious_stew")==0)
  container=ItemRegistry::defaults().find("minecraft:bowl");
 else if(std::strcmp(def.identifier,"minecraft:honey_bottle")==0)
  container=ItemRegistry::defaults().find("minecraft:glass_bottle");
 if(container!=kInvalidItem&&slot.count>1&&!inv.add(container,1))return false;
 if(!inv.consumeSelected(1)){
  if(container!=kInvalidItem&&slot.count>1)inv.remove(container,1);
  return false;
 }
 if(container!=kInvalidItem&&slot.count==1&&!inv.add(container,1))return false;
 s.hunger=std::min(20,s.hunger+nutrition);s.healthTimer=0.0f;return true;
}
bool SurvivalSystem::eatApple(SurvivalState& s,Inventory& inv)noexcept{
 const ItemId apple=ItemRegistry::defaults().find("minecraft:apple");
 if(s.creative||s.hunger>=20||apple==kInvalidItem||!inv.remove(apple,1))return false;
 s.hunger=std::min(20,s.hunger+4);s.healthTimer=0.0f;return true;
}
void SurvivalSystem::respawn(SurvivalState& s)noexcept{s.health=20;s.hunger=20;s.hungerTimer=0.0f;s.healthTimer=0.0f;}
} // namespace voxelcraft
