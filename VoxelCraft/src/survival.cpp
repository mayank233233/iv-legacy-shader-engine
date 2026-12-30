#include "voxelcraft/survival.hpp"
#include "voxelcraft/item_catalog.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
namespace voxelcraft {
namespace {
struct FoodValue{const char* id;int hunger;float saturation;};
const FoodValue* foodValue(const char* id) noexcept {
 static constexpr FoodValue foods[]={
  {"minecraft:apple",4,2.4f},{"minecraft:golden_apple",4,9.6f},{"minecraft:enchanted_golden_apple",4,9.6f},
  {"minecraft:golden_carrot",6,14.4f},{"minecraft:bread",5,6.0f},{"minecraft:carrot",3,3.6f},
  {"minecraft:potato",1,0.6f},{"minecraft:baked_potato",5,6.0f},{"minecraft:beetroot",1,1.2f},
  {"minecraft:melon_slice",2,1.2f},{"minecraft:sweet_berries",2,0.4f},{"minecraft:glow_berries",2,0.4f},
  {"minecraft:dried_kelp",1,0.6f},{"minecraft:cookie",2,0.4f},{"minecraft:pumpkin_pie",8,4.8f},
  {"minecraft:cooked_beef",8,12.8f},{"minecraft:cooked_porkchop",8,12.8f},
  {"minecraft:cooked_mutton",6,9.6f},{"minecraft:cooked_chicken",6,7.2f},
  {"minecraft:cooked_rabbit",5,6.0f},{"minecraft:cooked_cod",5,6.0f},{"minecraft:cooked_salmon",6,9.6f},
  {"minecraft:beef",3,1.8f},{"minecraft:porkchop",3,1.8f},{"minecraft:mutton",2,1.2f},
  {"minecraft:chicken",2,1.2f},{"minecraft:rabbit",3,1.8f},{"minecraft:cod",2,0.4f},
  {"minecraft:salmon",2,0.4f},{"minecraft:tropical_fish",1,0.2f},{"minecraft:pufferfish",1,0.2f},
  {"minecraft:rotten_flesh",4,0.8f},{"minecraft:spider_eye",2,3.2f},
  {"minecraft:poisonous_potato",2,1.2f},{"minecraft:chorus_fruit",4,2.4f},
  {"minecraft:honey_bottle",6,1.2f},{"minecraft:mushroom_stew",6,7.2f},
  {"minecraft:rabbit_stew",10,12.0f},{"minecraft:beetroot_soup",6,7.2f},
  {"minecraft:suspicious_stew",6,7.2f}
 };
 for(const auto& food:foods)if(std::strcmp(id,food.id)==0)return &food;
 return nullptr;
}
}
void SurvivalSystem::update(SurvivalState& s,float dt,bool moving)noexcept{
 if(s.creative||!s.alive()||dt<=0.0f)return;
 dt=std::min(dt,1.0f);
 s.hungerTimer+=dt;s.healthTimer+=dt;
 const float hungerInterval=moving?28.0f:55.0f;
 while(s.hungerTimer>=hungerInterval){s.hungerTimer-=hungerInterval;if(s.saturation>0.0f)s.saturation=std::max(0.0f,s.saturation-1.0f);else if(s.hunger>0)--s.hunger;}
 if(s.hunger>=18&&s.health<20&&s.healthTimer>=8.0f){s.healthTimer=0.0f;++s.health;}
 else if(s.hunger==0&&s.health>0&&s.healthTimer>=4.0f){s.healthTimer=0.0f;--s.health;}
 for(auto& effect:s.effects){
  if(!effect.active())continue;
  const float elapsed=std::min(dt,effect.duration);
  effect.duration=std::max(0.0f,effect.duration-elapsed);
  if(effect.kind==StatusEffectKind::Poison||effect.kind==StatusEffectKind::Regeneration||effect.kind==StatusEffectKind::Burning||effect.kind==StatusEffectKind::Wither){
   effect.tickTimer+=elapsed;
   const float interval=(effect.kind==StatusEffectKind::Poison||effect.kind==StatusEffectKind::Burning||effect.kind==StatusEffectKind::Wither)?1.0f:0.5f;
   while(effect.tickTimer>=interval){
    effect.tickTimer-=interval;
    if(effect.kind==StatusEffectKind::Poison){if(s.health>1)--s.health;}
    else if(effect.kind==StatusEffectKind::Burning)s.health=std::max(0,s.health-2);
    else if(effect.kind==StatusEffectKind::Wither)s.health=std::max(0,s.health-1);
    else if(s.health<20)++s.health;
   }
  }
  if(effect.duration<=0.0f)effect={};
 }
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
   const float toughness=inventory->armorToughness();
   const float effective=std::min(20.0f,std::max(armor/5.0f,armor-static_cast<float>(amount)/(2.0f+toughness/4.0f)));
   applied=std::max(1,static_cast<int>(std::ceil(static_cast<float>(amount)*(1.0f-effective/25.0f))));
   for(EquipmentSlot slot:{EquipmentSlot::Head,EquipmentSlot::Chest,EquipmentSlot::Legs,EquipmentSlot::Feet})
    inventory->damageEquipment(slot,1);
  }
 }
 s.health=std::max(0,s.health-applied);
}
bool SurvivalSystem::applyEffect(SurvivalState& s,StatusEffectKind kind,float duration,std::uint8_t amplifier)noexcept{
 if(static_cast<std::uint8_t>(kind)>static_cast<std::uint8_t>(StatusEffectKind::Levitation)||
    !std::isfinite(duration)||duration<=0.0f||duration>3600.0f||amplifier>3||s.creative||!s.alive())return false;
 for(auto& effect:s.effects)if(effect.active()&&effect.kind==kind){
  effect.duration=std::max(effect.duration,duration);
  effect.amplifier=std::max(effect.amplifier,amplifier);
  return true;
 }
 for(auto& effect:s.effects)if(!effect.active()){
  effect.kind=kind;effect.amplifier=amplifier;effect.duration=duration;effect.tickTimer=0.0f;return true;
 }
 return false;
}
bool SurvivalSystem::hasEffect(const SurvivalState& s,StatusEffectKind kind)noexcept{
 for(const auto& effect:s.effects)if(effect.active()&&effect.kind==kind)return true;
 return false;
}
float SurvivalSystem::movementMultiplier(const SurvivalState& s)noexcept{
 for(const auto& effect:s.effects)if(effect.active()&&effect.kind==StatusEffectKind::Slowness){
  static constexpr float multipliers[]={0.85f,0.65f,0.45f,0.25f};
  return multipliers[std::min<std::size_t>(effect.amplifier,3U)];
 }
 return 1.0f;
}
void SurvivalSystem::drainHunger(SurvivalState& s,int amount)noexcept{
 if(s.creative||amount<=0||!s.alive())return;
 s.hunger=std::max(0,s.hunger-amount);
 s.saturation=std::min(s.saturation,static_cast<float>(s.hunger));
 s.healthTimer=0.0f;
}
int SurvivalSystem::modifyAttackDamage(const SurvivalState& s,int baseDamage)noexcept{
 if(baseDamage<=0)return 0;
 for(const auto& effect:s.effects)if(effect.active()&&effect.kind==StatusEffectKind::Weakness){
  const int reduction=4*(static_cast<int>(effect.amplifier)+1);
  return std::max(0,baseDamage-reduction);
 }
 return baseDamage;
}
bool SurvivalSystem::eatSelectedFood(SurvivalState& s,Inventory& inv)noexcept{
 if(s.creative||s.hunger>=20||!s.alive())return false;
 const InventorySlot slot=inv.selected();if(slot.empty())return false;
 const auto& def=ItemRegistry::defaults().get(slot.item);
 if(!def.hasFlag(ItemFood))return false;
 const FoodValue* food=foodValue(def.identifier);
 if(!food||food->hunger<=0)return false;
 ItemId container=kInvalidItem;
 if(std::strcmp(def.identifier,"minecraft:mushroom_stew")==0||
    std::strcmp(def.identifier,"minecraft:rabbit_stew")==0||
    std::strcmp(def.identifier,"minecraft:beetroot_soup")==0||
    std::strcmp(def.identifier,"minecraft:suspicious_stew")==0)
  container=ItemRegistry::defaults().find("minecraft:bowl");
 else if(std::strcmp(def.identifier,"minecraft:honey_bottle")==0)
  container=ItemRegistry::defaults().find("minecraft:glass_bottle");
 if(container!=kInvalidItem&&!inv.add(container,1))return false;
 if(!inv.consumeSelected(1)){
  if(container!=kInvalidItem)inv.remove(container,1);
  return false;
 }
 s.hunger=std::min(20,s.hunger+food->hunger);
 s.saturation=std::min(static_cast<float>(s.hunger),s.saturation+food->saturation);
 s.healthTimer=0.0f;return true;
}
bool SurvivalSystem::eatApple(SurvivalState& s,Inventory& inv)noexcept{
 const ItemId apple=ItemRegistry::defaults().find("minecraft:apple");
 if(s.creative||s.hunger>=20||apple==kInvalidItem||!inv.remove(apple,1))return false;
 s.hunger=std::min(20,s.hunger+4);s.saturation=std::min(static_cast<float>(s.hunger),s.saturation+2.4f);s.healthTimer=0.0f;return true;
}
void SurvivalSystem::respawn(SurvivalState& s)noexcept{s.health=20;s.hunger=20;s.saturation=5.0f;s.hungerTimer=0.0f;s.healthTimer=0.0f;s.effects={};}
} // namespace voxelcraft
