#include "voxelcraft/survival.hpp"
#include "voxelcraft/item_catalog.hpp"
#include <algorithm>
namespace voxelcraft {
void SurvivalSystem::update(SurvivalState& s,float dt,bool moving)noexcept{
 if(s.creative||!s.alive()||dt<=0.0f)return;
 dt=std::min(dt,1.0f);
 s.hungerTimer+=dt;s.healthTimer+=dt;
 const float hungerInterval=moving?28.0f:55.0f;
 while(s.hungerTimer>=hungerInterval){s.hungerTimer-=hungerInterval;if(s.hunger>0)--s.hunger;}
 if(s.hunger>=18&&s.health<20&&s.healthTimer>=8.0f){s.healthTimer=0.0f;++s.health;}
 else if(s.hunger==0&&s.health>0&&s.healthTimer>=4.0f){s.healthTimer=0.0f;--s.health;}
}
void SurvivalSystem::damage(SurvivalState& s,int amount)noexcept{
 if(s.creative||amount<=0||!s.alive())return;
 s.health=std::max(0,s.health-amount);
}
bool SurvivalSystem::eatApple(SurvivalState& s,Inventory& inv)noexcept{
 const ItemId apple=ItemRegistry::defaults().find("minecraft:apple");
 if(s.creative||s.hunger>=20||apple==kInvalidItem||!inv.remove(apple,1))return false;
 s.hunger=std::min(20,s.hunger+4);s.healthTimer=0.0f;return true;
}
void SurvivalSystem::respawn(SurvivalState& s)noexcept{s.health=20;s.hunger=20;s.hungerTimer=0.0f;s.healthTimer=0.0f;}
} // namespace voxelcraft
