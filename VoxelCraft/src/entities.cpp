#include "voxelcraft/entities.hpp"
#include "voxelcraft/block.hpp"
#include "voxelcraft/item_catalog.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
namespace voxelcraft {
namespace {
constexpr std::size_t kMaxAnimals=24,kMaxHostiles=64,kMaxProjectiles=128;
int maxHostileHealth(HostileKind kind,std::uint8_t size)noexcept{
 switch(kind){
 case HostileKind::Spider:case HostileKind::CaveSpider:return 16;
 case HostileKind::Witch:case HostileKind::Pillager:case HostileKind::Vindicator:case HostileKind::Evoker:return 24;
 case HostileKind::Guardian:return 30;
 case HostileKind::Enderman:return 40;
 case HostileKind::ElderGuardian:return 80;
 case HostileKind::Ravager:return 60;
 case HostileKind::Vex:return 14;
 case HostileKind::Blaze:return 20;
 case HostileKind::Ghast:return 10;
 case HostileKind::Warden:return 500;
 case HostileKind::Breeze:case HostileKind::Shulker:return 30;
 case HostileKind::Bogged:case HostileKind::Piglin:return 16;
 case HostileKind::WitherSkeleton:case HostileKind::ZombieVillager:return 20;
 case HostileKind::PiglinBrute:return 50;
 case HostileKind::Hoglin:case HostileKind::Zoglin:return 40;
 case HostileKind::Silverfish:case HostileKind::Endermite:return 8;
 case HostileKind::Wither:return 300;
 case HostileKind::Slime:case HostileKind::MagmaCube:return static_cast<int>(size)*static_cast<int>(size);
 default:return 20;
 }
}
}
std::uint32_t EntityManager::nextRandom(std::uint32_t& s)noexcept{
 s^=s<<13U;s^=s>>17U;s^=s<<5U;return s;
}
bool EntityManager::findGrassSurface(const ChunkManager& world,int x,int z,float& feetY)const noexcept{
 for(int y=static_cast<int>(world.sectionCount())*16-2;y>=0;--y){
  const BlockId id=world.getBlock(x,y,z);
  if(id==kAir)continue;
  if(id!=kGrass&&id!=kSnowBlock)return false;
  if(world.getBlock(x,y+1,z)!=kAir)return false;
  feetY=static_cast<float>(y+1);
  return true;
 }
 return false;
}
void EntityManager::spawnForChunks(const ChunkManager& world){
 for(const auto& entry:world.chunks()){
  const ChunkPos p=entry.first;
  if(considered_.find(p)!=considered_.end())continue;
  considered_.insert(p);
  if(animals_.size()>=kMaxAnimals)continue;
  std::uint32_t h=static_cast<std::uint32_t>(p.x)*0x9E3779B9U^
                  static_cast<std::uint32_t>(p.z)*0x85EBCA6BU^0xC0A11A15U;
  h^=h>>16U;h*=0x7FEB352DU;h^=h>>15U;
  if((h&3U)!=0U)continue;
  const int lx=3+static_cast<int>((h>>8U)%10U);
  const int lz=3+static_cast<int>((h>>16U)%10U);
  const std::int64_t wx64=static_cast<std::int64_t>(p.x)*16+lx;
  const std::int64_t wz64=static_cast<std::int64_t>(p.z)*16+lz;
  if(wx64<-2147483648LL||wx64>2147483647LL||wz64<-2147483648LL||wz64>2147483647LL)continue;
  const int wx=static_cast<int>(wx64),wz=static_cast<int>(wz64);
  float y=0.0f;if(!findGrassSurface(world,wx,wz,y))continue;
  AnimalEntity animal;
  animal.x=static_cast<float>(wx)+0.5f;animal.y=y;animal.z=static_cast<float>(wz)+0.5f;
  animal.randomState=h|1U;
  animal.kind=static_cast<AnimalKind>((h>>4U)%3U);
  animal.yaw=static_cast<float>((h>>12U)%360U);
  animal.thinkTimer=1.0f+static_cast<float>((h>>20U)%30U)/10.0f;
  animals_.push_back(animal);
 }
}
bool EntityManager::findSolidSurface(const ChunkManager& world,int x,int z,float& feetY)const noexcept{
 for(int y=static_cast<int>(world.sectionCount())*16-3;y>=0;--y){
  const BlockId id=world.getBlock(x,y,z);
  const auto& definition=BlockRegistry::defaults().get(id);
  if(id==kAir||!definition.solid)continue;
  if(world.getBlock(x,y+1,z)!=kAir||world.getBlock(x,y+2,z)!=kAir)continue;
  feetY=static_cast<float>(y+1);
  return true;
 }
 return false;
}
bool EntityManager::findWaterSurface(const ChunkManager& world,int x,int z,float& feetY)const noexcept{
 for(int y=static_cast<int>(world.sectionCount())*16-3;y>=0;--y){
  const BlockId id=world.getBlock(x,y,z);
  if(id==kAir||id==kWater)continue;
  const auto& definition=BlockRegistry::defaults().get(id);
  if(!definition.solid)continue;
  if(world.getBlock(x,y+1,z)!=kWater||world.getBlock(x,y+2,z)!=kWater)continue;
  feetY=static_cast<float>(y+1);
  return true;
 }
 return false;
}
bool EntityManager::restoreAnimals(const std::vector<AnimalEntity>& animals)noexcept{
 if(animals.size()>kMaxAnimals)return false;
 for(const auto& animal:animals){
  if(!std::isfinite(animal.x)||!std::isfinite(animal.y)||!std::isfinite(animal.z)||
     !std::isfinite(animal.yaw)||!std::isfinite(animal.thinkTimer)||!std::isfinite(animal.walkTimer)||
     !std::isfinite(animal.knockbackX)||!std::isfinite(animal.knockbackZ)||
     std::fabs(animal.knockbackX)>5.0f||std::fabs(animal.knockbackZ)>5.0f||
     std::fabs(animal.x)>10000000.0f||std::fabs(animal.y)>10000000.0f||std::fabs(animal.z)>10000000.0f||
     animal.yaw<0.0f||animal.yaw>=360.0f||animal.health<1||animal.health>10||
     animal.thinkTimer<0.0f||animal.thinkTimer>60.0f||
     animal.walkTimer<0.0f||animal.walkTimer>60.0f||animal.randomState==0U||
     static_cast<std::uint8_t>(animal.kind)>static_cast<std::uint8_t>(AnimalKind::Cow))return false;
 }
 try{
  animals_=animals;
  for(const auto& animal:animals_){
   const int x=static_cast<int>(std::floor(animal.x));
   const int z=static_cast<int>(std::floor(animal.z));
   considered_.insert({ChunkManager::chunkCoordinate(x),ChunkManager::chunkCoordinate(z)});
  }
  return true;
 }catch(...){return false;}
}
bool EntityManager::hasTarget(float ox,float oy,float oz,float dx,float dy,float dz,float reach)const noexcept{
 if(!std::isfinite(ox)||!std::isfinite(oy)||!std::isfinite(oz)||!std::isfinite(dx)||!std::isfinite(dy)||!std::isfinite(dz)||!std::isfinite(reach)||reach<=0.0f)return false;
 const float length=std::sqrt(dx*dx+dy*dy+dz*dz);if(length<0.0001f)return false;
 dx/=length;dy/=length;dz/=length;
 float nearest=reach+1.0f;
 for(const auto& a:animals_){
  const float tx=a.x-ox,ty=(a.y+0.55f)-oy,tz=a.z-oz;
  const float along=tx*dx+ty*dy+tz*dz;
  if(along<0.0f||along>reach||along>=nearest)continue;
  const float px=tx-along*dx,py=ty-along*dy,pz=tz-along*dz;
  if(px*px+py*py+pz*pz<=0.48f*0.48f)nearest=along;
 }
 return nearest<=reach;
}
bool EntityManager::attackTargetWithItem(float ox,float oy,float oz,float dx,float dy,float dz,ItemId weapon)noexcept{
 const auto& definition=ItemRegistry::defaults().get(weapon);
 if(!definition.hasFlag(ItemWeapon)&&!definition.hasFlag(ItemTool))return false;
 const ItemCombatProfile profile=ItemRegistry::defaults().combatProfile(weapon);
 return attackTarget(ox,oy,oz,dx,dy,dz,profile.reach,profile.damage,profile.knockback);
}
bool EntityManager::attackTarget(float ox,float oy,float oz,float dx,float dy,float dz,float reach,int damage,float knockback)noexcept{
 if(damage<=0||!std::isfinite(knockback)||knockback<0.0f||knockback>8.0f)return false;
 if(!std::isfinite(ox)||!std::isfinite(oy)||!std::isfinite(oz)||!std::isfinite(dx)||!std::isfinite(dy)||!std::isfinite(dz)||!std::isfinite(reach)||reach<=0.0f)return false;
 const float length=std::sqrt(dx*dx+dy*dy+dz*dz);if(length<0.0001f)return false;
 dx/=length;dy/=length;dz/=length;
 auto target=animals_.end();float nearest=reach+1.0f;
 for(auto it=animals_.begin();it!=animals_.end();++it){
  const float tx=it->x-ox,ty=(it->y+0.55f)-oy,tz=it->z-oz;
  const float along=tx*dx+ty*dy+tz*dz;
  if(along<0.0f||along>reach||along>=nearest)continue;
  const float px=tx-along*dx,py=ty-along*dy,pz=tz-along*dz;
  if(px*px+py*py+pz*pz<=0.48f*0.48f){nearest=along;target=it;}
 }
 if(target==animals_.end())return false;
 const float awayX=target->x-ox,awayZ=target->z-oz;
 const float horizontalLength=std::sqrt(awayX*awayX+awayZ*awayZ);
 const float impulse=knockback;
 if(horizontalLength>0.0001f){
  target->knockbackX=std::max(-5.0f,std::min(5.0f,target->knockbackX+awayX/horizontalLength*impulse));
  target->knockbackZ=std::max(-5.0f,std::min(5.0f,target->knockbackZ+awayZ/horizontalLength*impulse));
 }else{
  const float fallbackLength=std::sqrt(dx*dx+dz*dz);
  if(fallbackLength>0.0001f){
   target->knockbackX=std::max(-5.0f,std::min(5.0f,target->knockbackX+dx/fallbackLength*impulse));
   target->knockbackZ=std::max(-5.0f,std::min(5.0f,target->knockbackZ+dz/fallbackLength*impulse));
  }
 }
  target->health=std::max(0,target->health-damage);
 if(target->health==0){
  const auto& registry=ItemRegistry::defaults();
  const char* meat=target->kind==AnimalKind::Sheep?"minecraft:mutton":
                   target->kind==AnimalKind::Pig?"minecraft:porkchop":"minecraft:beef";
  const ItemId item=registry.find(meat);
  if(item!=kInvalidItem){
   const std::uint16_t count=static_cast<std::uint16_t>(1U+(nextRandom(target->randomState)&1U));
   spawnDrop(item,count,target->x,target->y+0.15f,target->z,0.0f);
  }
  animals_.erase(target);
 }
 return true;
}
bool EntityManager::spawnHostile(HostileKind kind,float x,float y,float z,std::uint32_t seed)noexcept{
 if(static_cast<std::uint8_t>(kind)>static_cast<std::uint8_t>(HostileKind::Wither)||
    !std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||
    std::fabs(x)>10000000.0f||std::fabs(y)>10000000.0f||std::fabs(z)>10000000.0f||
    hostiles_.size()>=kMaxHostiles)return false;
 try{
  HostileMob mob;mob.x=x;mob.y=y;mob.z=z;mob.kind=kind;mob.randomState=seed?seed:1U;
  mob.size=(kind==HostileKind::Slime||kind==HostileKind::MagmaCube)?2U:1U;
  mob.health=maxHostileHealth(kind,mob.size);
  mob.attackCooldown=0.35f+static_cast<float>(nextRandom(mob.randomState)%100U)/100.0f;
  hostiles_.push_back(mob);return true;
 }catch(...){return false;}
}
bool EntityManager::restoreHostiles(const std::vector<HostileMob>& hostiles)noexcept{
 if(hostiles.size()>kMaxHostiles)return false;
 for(const auto& mob:hostiles){
  if(!std::isfinite(mob.x)||!std::isfinite(mob.y)||!std::isfinite(mob.z)||
     !std::isfinite(mob.yaw)||!std::isfinite(mob.attackCooldown)||!std::isfinite(mob.fuseTimer)||!std::isfinite(mob.burningTimer)||
     !std::isfinite(mob.knockbackX)||!std::isfinite(mob.knockbackZ)||
     std::fabs(mob.x)>10000000.0f||std::fabs(mob.y)>10000000.0f||std::fabs(mob.z)>10000000.0f||
     mob.yaw<0.0f||mob.yaw>=360.0f||mob.health<1||mob.health>maxHostileHealth(mob.kind,mob.size)||
     mob.attackCooldown<0.0f||mob.attackCooldown>30.0f||mob.fuseTimer<0.0f||((mob.kind==HostileKind::Phantom||mob.kind==HostileKind::Vex||mob.kind==HostileKind::Blaze||mob.kind==HostileKind::Ghast||mob.kind==HostileKind::Wither)?mob.fuseTimer>6.2833f:mob.fuseTimer>2.0f)||mob.burningTimer<0.0f||mob.burningTimer>=1.0f||
     std::fabs(mob.knockbackX)>8.0f||std::fabs(mob.knockbackZ)>8.0f||mob.randomState==0U||
     static_cast<std::uint8_t>(mob.kind)>static_cast<std::uint8_t>(HostileKind::Wither)||
     (mob.size!=1U&&mob.size!=2U&&mob.size!=4U)||
     (mob.kind!=HostileKind::Slime&&mob.kind!=HostileKind::MagmaCube&&mob.size!=1U)||
     ((mob.kind==HostileKind::Slime||mob.kind==HostileKind::MagmaCube)&&mob.health>static_cast<int>(mob.size*mob.size)))return false;
 }
 try{
  hostiles_=hostiles;
  for(const auto& mob:hostiles_){
   const int x=static_cast<int>(std::floor(mob.x)),z=static_cast<int>(std::floor(mob.z));
   considered_.insert({ChunkManager::chunkCoordinate(x),ChunkManager::chunkCoordinate(z)});
  }
  return true;
 }catch(...){return false;}
}
bool EntityManager::restoreProjectiles(const std::vector<MobProjectile>& projectiles)noexcept{
 if(projectiles.size()>kMaxProjectiles)return false;
 for(const auto& p:projectiles){
  if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||
     !std::isfinite(p.velocityX)||!std::isfinite(p.velocityY)||!std::isfinite(p.velocityZ)||
     !std::isfinite(p.lifetime)||std::fabs(p.x)>10000000.0f||std::fabs(p.y)>10000000.0f||
     std::fabs(p.z)>10000000.0f||std::fabs(p.velocityX)>30.0f||std::fabs(p.velocityY)>30.0f||
     std::fabs(p.velocityZ)>30.0f||p.lifetime<0.0f||p.lifetime>10.0f||
     static_cast<std::uint8_t>(p.kind)>static_cast<std::uint8_t>(ProjectileKind::WitherSkull))return false;
 }
 try{projectiles_=projectiles;return true;}catch(...){return false;}
}
void EntityManager::spawnHostilesNear(const ChunkManager& world,float px,float py,float pz)noexcept{
 if(hostiles_.size()>=kMaxHostiles||!std::isfinite(px)||!std::isfinite(py)||!std::isfinite(pz)||std::fabs(px)>10000000.0f||std::fabs(pz)>10000000.0f)return;
 for(int attempt=0;attempt<8&&hostiles_.size()<kMaxHostiles;++attempt){
  const std::uint32_t r=nextRandom(hostileRandomState_);
  const int distance=10+static_cast<int>((r>>5U)%13U);
  const float angle=static_cast<float>((r>>13U)%6284U)/1000.0f;
  const int x=static_cast<int>(std::floor(px+std::cos(angle)*static_cast<float>(distance)));
  const int z=static_cast<int>(std::floor(pz+std::sin(angle)*static_cast<float>(distance)));
  const ChunkPos chunk{ChunkManager::chunkCoordinate(x),ChunkManager::chunkCoordinate(z)};
  if(!world.findChunk(chunk))continue;
  float feet=0.0f;
  const bool underwater=findWaterSurface(world,x,z,feet);
  if(!underwater&&!findSolidSurface(world,x,z,feet))continue;
  const int lightY=static_cast<int>(feet)+1;
  if(world.getSkyLight(x,lightY,z)>7U||world.getBlockLight(x,lightY,z)>7U)continue;
  const float dx=static_cast<float>(x)+0.5f-px,dz=static_cast<float>(z)+0.5f-pz;
  if(dx*dx+dz*dz<64.0f)continue;
  const std::uint32_t rare=(r>>20U)&0xffU;
  const HostileKind kind=underwater?(rare<16U?HostileKind::ElderGuardian:(rare<96U?HostileKind::Guardian:HostileKind::Drowned)):
                         rare<2U?HostileKind::ZombieVillager:
                         rare<4U?HostileKind::Bogged:
                         rare<7U?HostileKind::Phantom:
                         rare<11U?HostileKind::Enderman:
                         rare<15U?HostileKind::Slime:
                         rare==15U?HostileKind::Witch:
                         rare<27U?HostileKind::Stray:
                         rare<39U?HostileKind::Husk:
                         rare<55U?HostileKind::CaveSpider:
                         rare<61U?HostileKind::Pillager:
                         rare<65U?HostileKind::Vindicator:
                         rare<68U?HostileKind::Evoker:
                         rare<72U?HostileKind::Ravager:
                         rare<76U?HostileKind::Vex:
                         static_cast<HostileKind>((r>>25U)%4U);
  const float spawnY=kind==HostileKind::Phantom?feet+7.0f:feet;
  spawnHostile(kind,static_cast<float>(x)+0.5f,spawnY,static_cast<float>(z)+0.5f,r|1U);
 }
}
void EntityManager::updateHostiles(ChunkManager& world,float dt,PlayerState& player,
                                   SurvivalState& survival,Inventory& inventory)noexcept{
 if(!std::isfinite(dt)||dt<=0.0f||!survival.alive())return;
 dt=std::min(dt,0.1f);
 if(SurvivalSystem::hasEffect(survival,StatusEffectKind::Levitation))
  player.velocityY=std::min(5.0f,player.velocityY+6.0f*dt);
 hostileSpawnTimer_-=dt;
 if(hostileSpawnTimer_<=0.0f){
  spawnHostilesNear(world,player.x,player.y,player.z);
  hostileSpawnTimer_=8.0f;
 }
 for(auto& mob:hostiles_){
  mob.attackCooldown=std::max(0.0f,mob.attackCooldown-dt);
  if(mob.kind==HostileKind::Enderman){
   const int currentX=static_cast<int>(std::floor(mob.x));
   const int currentY=static_cast<int>(std::floor(mob.y+0.5f));
   const int currentZ=static_cast<int>(std::floor(mob.z));
   if(world.getBlock(currentX,currentY,currentZ)==kWater)mob.primed=true;
   if(mob.primed){
    bool teleported=false;
    for(int attempt=0;attempt<16&&!teleported;++attempt){
     const std::uint32_t random=nextRandom(mob.randomState);
     const int offsetX=static_cast<int>((random>>3U)%9U)-4;
     const int offsetZ=static_cast<int>((random>>13U)%9U)-4;
     if(std::abs(offsetX)+std::abs(offsetZ)<3)continue;
     const int tx=currentX+offsetX,tz=currentZ+offsetZ;
     if(!world.findChunk({ChunkManager::chunkCoordinate(tx),ChunkManager::chunkCoordinate(tz)}))continue;
     float feet=0.0f;
     if(!findSolidSurface(world,tx,tz,feet))continue;
     if(world.getBlock(tx,static_cast<int>(feet+0.5f),tz)==kWater)continue;
     mob.x=static_cast<float>(tx)+0.5f;mob.y=feet;mob.z=static_cast<float>(tz)+0.5f;
     mob.knockbackX=0.0f;mob.knockbackZ=0.0f;mob.primed=false;
     mob.attackCooldown=1.0f;teleported=true;
    }
    continue;
   }
  }
  const float knockback=std::sqrt(mob.knockbackX*mob.knockbackX+mob.knockbackZ*mob.knockbackZ);
  if(knockback>0.001f){
   const float nx=mob.x+mob.knockbackX*dt,nz=mob.z+mob.knockbackZ*dt;float ny=0.0f;
   if(findSolidSurface(world,static_cast<int>(std::floor(nx)),static_cast<int>(std::floor(nz)),ny)&&
      std::fabs(ny-mob.y)<=1.05f){mob.x=nx;mob.z=nz;mob.y=ny;}
   else{mob.knockbackX=0.0f;mob.knockbackZ=0.0f;}
   const float damping=std::max(0.0f,1.0f-7.0f*dt);
   mob.knockbackX*=damping;mob.knockbackZ*=damping;
  }
  const int lightX=static_cast<int>(std::floor(mob.x));
  const int lightY=static_cast<int>(std::floor(mob.y+1.0f));
  const int lightZ=static_cast<int>(std::floor(mob.z));
  const bool sunExposed=(mob.kind==HostileKind::Zombie||mob.kind==HostileKind::ZombieVillager||mob.kind==HostileKind::Skeleton||mob.kind==HostileKind::Stray||mob.kind==HostileKind::Bogged||mob.kind==HostileKind::WitherSkeleton||mob.kind==HostileKind::Phantom)&&
      world.getSkyLight(lightX,lightY,lightZ)>=12U&&world.getBlock(lightX,lightY,lightZ)!=kWater;
  if(sunExposed){
   mob.burningTimer+=dt;
   if(mob.burningTimer>=1.0f){
    mob.burningTimer-=1.0f;mob.health=std::max(0,mob.health-2);
    if(mob.health==0){dropHostileLoot(mob);continue;}
   }
  }else mob.burningTimer=0.0f;
  const float dx=player.x-mob.x,dz=player.z-mob.z;
  const float distance=std::sqrt(dx*dx+dz*dz);
  if(mob.kind==HostileKind::Piglin&&!mob.primed){
   const auto& registry=ItemRegistry::defaults();
   const bool goldArmor=
    inventory.equipment(EquipmentSlot::Head).item==registry.find("minecraft:golden_helmet")||
    inventory.equipment(EquipmentSlot::Chest).item==registry.find("minecraft:golden_chestplate")||
    inventory.equipment(EquipmentSlot::Legs).item==registry.find("minecraft:golden_leggings")||
    inventory.equipment(EquipmentSlot::Feet).item==registry.find("minecraft:golden_boots");
   if(goldArmor)continue;
  }
  if(distance>36.0f){mob.health=0;continue;}
  if(distance>0.001f){mob.yaw=std::atan2(dx,dz)*57.2957795131f;if(mob.yaw<0.0f)mob.yaw+=360.0f;}
  if(mob.kind==HostileKind::Vex){
   mob.fuseTimer=std::fmod(mob.fuseTimer+dt*1.8f,6.28318530718f);
   const float vx=player.x-mob.x,vy=(player.y+0.9f+std::sin(mob.fuseTimer)*0.45f)-mob.y,vz=player.z-mob.z;
   const float fullDistance=std::sqrt(vx*vx+vy*vy+vz*vz);
   if(fullDistance<=1.35f){
    if(mob.attackCooldown<=0.0f){
     SurvivalSystem::damage(survival,4,&inventory,false,true);
     const float horizontal=std::sqrt(dx*dx+dz*dz);
     if(horizontal>0.001f){player.velocityX+=dx/horizontal*2.5f;player.velocityZ+=dz/horizontal*2.5f;}
     mob.attackCooldown=0.9f;
    }
   }else if(fullDistance>0.001f){
    const float step=std::min(fullDistance,4.2f*dt);
    const float nx=mob.x+vx/fullDistance*step;
    const float ny=mob.y+vy/fullDistance*step;
    const float nz=mob.z+vz/fullDistance*step;
    if(world.findChunk({ChunkManager::chunkCoordinate(static_cast<int>(std::floor(nx))),
                        ChunkManager::chunkCoordinate(static_cast<int>(std::floor(nz)))})){
     mob.x=nx;mob.y=ny;mob.z=nz;
    }
   }
   continue;
  }
  if(mob.kind==HostileKind::Phantom){
   mob.fuseTimer=std::fmod(mob.fuseTimer+dt*0.65f,6.28318530718f);
   const float playerDx=player.x-mob.x;
   const float playerDy=(player.y+0.8f)-mob.y;
   const float playerDz=player.z-mob.z;
   const float fullDistance=std::sqrt(playerDx*playerDx+playerDy*playerDy+playerDz*playerDz);
   if(fullDistance<12.0f)mob.primed=true;
   else if(fullDistance>18.0f)mob.primed=false;
   const float phase=mob.fuseTimer;
   const float targetX=mob.primed?player.x:player.x+std::cos(phase)*5.5f;
   const float targetZ=mob.primed?player.z:player.z+std::sin(phase)*5.5f;
   const float targetY=mob.primed?player.y+0.8f:player.y+5.0f+std::sin(phase*2.0f)*1.2f;
   const float vx=targetX-mob.x,vy=targetY-mob.y,vz=targetZ-mob.z;
   const float length=std::sqrt(vx*vx+vy*vy+vz*vz);
   if(length<1.6f&&mob.primed){
    if(mob.attackCooldown<=0.0f){
     SurvivalSystem::damage(survival,6,&inventory,false,true);
     const float horizontal=std::sqrt(dx*dx+dz*dz);
     if(horizontal>0.001f){player.velocityX+=dx/horizontal*2.8f;player.velocityZ+=dz/horizontal*2.8f;}
     mob.attackCooldown=1.8f;mob.primed=false;
    }
   }else if(length>0.001f){
    const float speed=mob.primed?7.0f:3.2f;
    const float step=std::min(length,speed*dt);
    const float nx=mob.x+vx/length*step;
    const float ny=mob.y+vy/length*step;
    const float nz=mob.z+vz/length*step;
    const int bx=static_cast<int>(std::floor(nx)),by=static_cast<int>(std::floor(ny+0.7f)),bz=static_cast<int>(std::floor(nz));
    if(world.findChunk({ChunkManager::chunkCoordinate(bx),ChunkManager::chunkCoordinate(bz)})&&
       !BlockRegistry::defaults().get(world.getBlock(bx,by,bz)).solid){mob.x=nx;mob.y=ny;mob.z=nz;}
   }
   continue;
  }
  if(mob.kind==HostileKind::Creeper){
   if(distance<=3.0f){
    mob.primed=true;mob.fuseTimer+=dt;
    if(mob.fuseTimer>=1.5f){
     const float radius=4.0f;
     if(distance<radius){
      const float falloff=1.0f-distance/radius;
      const int damage=std::max(1,static_cast<int>(std::ceil(12.0f*falloff)));
      SurvivalSystem::damage(survival,damage,&inventory,false,true);
      const float inv=distance>0.001f?1.0f/distance:0.0f;
      player.velocityX+=(distance>0.001f?dx*inv:0.0f)*5.0f*falloff;
      player.velocityZ+=(distance>0.001f?dz*inv:1.0f)*5.0f*falloff;
     }
     const int centerX=static_cast<int>(std::floor(mob.x));
     const int centerY=static_cast<int>(std::floor(mob.y+0.5f));
     const int centerZ=static_cast<int>(std::floor(mob.z));
     for(int by=centerY-3;by<=centerY+3;++by){
      for(int bz=centerZ-3;bz<=centerZ+3;++bz){
       for(int bx=centerX-3;bx<=centerX+3;++bx){
        const float ox=static_cast<float>(bx-centerX)+0.5f;
        const float oy=static_cast<float>(by-centerY)+0.5f;
        const float oz=static_cast<float>(bz-centerZ)+0.5f;
        const float distanceSquared=ox*ox+oy*oy+oz*oz;
        if(distanceSquared>12.25f)continue;
        const BlockId block=world.getBlock(bx,by,bz);
        const auto& definition=BlockRegistry::defaults().get(block);
        if(block==kAir||!definition.solid)continue;
        const float distance=std::sqrt(distanceSquared);
        const float remaining=3.5f-distance-definition.blastResistance*0.20f;
        const float random=static_cast<float>(nextRandom(mob.randomState)&0xffffU)/65535.0f*0.65f;
        if(remaining>random&&world.findChunk({ChunkManager::chunkCoordinate(bx),ChunkManager::chunkCoordinate(bz)})){
         try{world.setBlock(bx,by,bz,kAir);}catch(...){}
        }
       }
      }
     }
     const ItemId powder=ItemRegistry::defaults().find("minecraft:gunpowder");
     if(powder!=kInvalidItem)spawnDrop(powder,static_cast<std::uint16_t>(1U+(nextRandom(mob.randomState)&1U)),mob.x,mob.y+0.2f,mob.z);
     mob.health=0;continue;
    }
   }else{mob.primed=false;mob.fuseTimer=0.0f;}
   if(mob.primed)continue;
  }
  const bool witch=mob.kind==HostileKind::Witch;
  const bool pillager=mob.kind==HostileKind::Pillager;
  const bool evoker=mob.kind==HostileKind::Evoker;
  const bool guardian=mob.kind==HostileKind::Guardian||mob.kind==HostileKind::ElderGuardian;
  const bool elderGuardian=mob.kind==HostileKind::ElderGuardian;
  const bool warden=mob.kind==HostileKind::Warden;
  const bool breeze=mob.kind==HostileKind::Breeze;
  const bool blaze=mob.kind==HostileKind::Blaze;
  const bool ghast=mob.kind==HostileKind::Ghast;
  const bool bogged=mob.kind==HostileKind::Bogged;
  const bool shulker=mob.kind==HostileKind::Shulker;
  const bool witherBoss=mob.kind==HostileKind::Wither;
  const bool rangedMob=mob.kind==HostileKind::Skeleton||witch||
      mob.kind==HostileKind::Stray||mob.kind==HostileKind::Drowned||pillager||evoker||guardian||
      warden||breeze||blaze||ghast||bogged||shulker||witherBoss;
  float minimumRange=4.0f,maximumRange=13.0f;
  if(guardian){minimumRange=6.0f;maximumRange=elderGuardian?18.0f:14.0f;}
  else if(warden){minimumRange=5.0f;maximumRange=16.0f;}
  else if(witherBoss){minimumRange=5.0f;maximumRange=18.0f;}
  else if(breeze){minimumRange=4.0f;maximumRange=14.0f;}
  else if(ghast){minimumRange=5.0f;maximumRange=18.0f;}
  else if(blaze){minimumRange=4.0f;maximumRange=14.0f;}
  else if(shulker){minimumRange=4.0f;maximumRange=16.0f;}
  else if(witch){minimumRange=3.0f;maximumRange=13.0f;}
  else if(mob.kind==HostileKind::Drowned||pillager){minimumRange=5.0f;maximumRange=15.0f;}
  else if(evoker){minimumRange=4.0f;maximumRange=12.0f;}
  if(rangedMob&&distance>=minimumRange&&distance<=maximumRange){
   if(mob.attackCooldown<=0.0f&&projectiles_.size()<kMaxProjectiles){
    const float tx=player.x-mob.x,ty=(player.y+1.0f)-(mob.y+1.15f),tz=player.z-mob.z;
    const float length=std::sqrt(tx*tx+ty*ty+tz*tz);
    if(length>0.001f){
     const float speed=(warden||witherBoss)?20.0f:(guardian?24.0f:(breeze?10.0f:((blaze||ghast)?8.0f:(shulker?6.0f:(witch?7.0f:(evoker?8.0f:((mob.kind==HostileKind::Drowned||pillager)?11.0f:9.0f)))))));
     const float flightTime=std::min(1.5f,length/speed);
     const float verticalVelocity=ty/length*speed+((guardian||warden||witherBoss||breeze||ghast||shulker)?0.0f:2.0f*flightTime);
     try{
      ProjectileKind projectileKind=ProjectileKind::Arrow;
      if(witch){
       const std::uint32_t potionRoll=nextRandom(mob.randomState)%4U;
       projectileKind=potionRoll==0U?ProjectileKind::SlownessPotion:
                      potionRoll==1U?ProjectileKind::WeaknessPotion:ProjectileKind::PoisonPotion;
      }else if(mob.kind==HostileKind::Stray)projectileKind=ProjectileKind::SlownessArrow;
      else if(bogged)projectileKind=ProjectileKind::PoisonArrow;
      else if(mob.kind==HostileKind::Drowned)projectileKind=ProjectileKind::Trident;
      else if(pillager)projectileKind=ProjectileKind::CrossbowBolt;
      else if(evoker)projectileKind=ProjectileKind::EvokerBolt;
      else if(guardian)projectileKind=elderGuardian?ProjectileKind::ElderGuardianBeam:ProjectileKind::GuardianBeam;
      else if(warden)projectileKind=ProjectileKind::SonicBoom;
      else if(witherBoss)projectileKind=ProjectileKind::WitherSkull;
      else if(breeze)projectileKind=ProjectileKind::WindCharge;
      else if(blaze)projectileKind=ProjectileKind::Fireball;
      else if(ghast)projectileKind=ProjectileKind::LargeFireball;
      else if(shulker)projectileKind=ProjectileKind::ShulkerBullet;
      const float lifetime=(warden?1.0f:3.0f);
      projectiles_.push_back({mob.x,mob.y+1.15f,mob.z,tx/length*speed,verticalVelocity,tz/length*speed,lifetime,projectileKind});
      mob.attackCooldown=(warden||witherBoss)?2.4f:(shulker?4.0f:(guardian?(elderGuardian?3.0f:2.2f):(witch?2.8f:(evoker?2.5f:((mob.kind==HostileKind::Drowned||ghast)?2.5f:(pillager?2.2f:(breeze?2.2f:2.0f)))))));
     }catch(...){mob.attackCooldown=0.25f;}
    }
   }
   if(!witherBoss)continue;
  }
  if(shulker)continue;
  if(witherBoss){
   mob.fuseTimer=std::fmod(mob.fuseTimer+dt*(mob.health<=150?1.8f:1.0f),6.28318530718f);
   if(distance<=2.5f&&mob.attackCooldown<=0.0f){
    SurvivalSystem::damage(survival,12,&inventory,false,true);
    SurvivalSystem::applyEffect(survival,StatusEffectKind::Wither,8.0f,0);
    const float horizontal=std::sqrt(dx*dx+dz*dz);
    if(horizontal>0.001f){player.velocityX+=dx/horizontal*3.0f;player.velocityZ+=dz/horizontal*3.0f;}
    mob.attackCooldown=1.5f;
   }else{
    const float targetX=player.x+std::cos(mob.fuseTimer)*2.0f;
    const float targetZ=player.z+std::sin(mob.fuseTimer)*2.0f;
    const float targetY=player.y+2.5f+std::sin(mob.fuseTimer*2.0f)*0.6f;
    const float vx=targetX-mob.x,vy=targetY-mob.y,vz=targetZ-mob.z;
    const float length=std::sqrt(vx*vx+vy*vy+vz*vz);
    if(length>0.001f){
     const float step=std::min(length,(mob.health<=150?3.2f:2.0f)*dt);
     mob.x+=vx/length*step;mob.y+=vy/length*step;mob.z+=vz/length*step;
    }
   }
   continue;
  }
  if(mob.kind==HostileKind::Witch&&distance<minimumRange&&distance>0.001f){
   const float nx=mob.x-dx/distance*1.5f*dt,nz=mob.z-dz/distance*1.5f*dt;float ny=0.0f;
   if(findSolidSurface(world,static_cast<int>(std::floor(nx)),static_cast<int>(std::floor(nz)),ny)&&std::fabs(ny-mob.y)<=1.05f){
    mob.x=nx;mob.z=nz;mob.y=ny;
   }
   continue;
  }
  const bool spiderMob=mob.kind==HostileKind::Spider||mob.kind==HostileKind::CaveSpider;
  const bool vindicator=mob.kind==HostileKind::Vindicator;
  const bool ravager=mob.kind==HostileKind::Ravager;
  const bool piglin=mob.kind==HostileKind::Piglin;
  const bool piglinBrute=mob.kind==HostileKind::PiglinBrute;
  const bool wardenMob=mob.kind==HostileKind::Warden;
  const bool hoglin=mob.kind==HostileKind::Hoglin||mob.kind==HostileKind::Zoglin;
  const bool smallBug=mob.kind==HostileKind::Silverfish||mob.kind==HostileKind::Endermite;
  if(ravager&&distance>2.2f&&distance<10.0f&&mob.attackCooldown<=0.0f)mob.primed=true;
  float range=1.25f;
  if(ravager)range=2.2f;
  else if(hoglin)range=2.0f;
  else if(guardian)range=1.6f;
  else if(wardenMob)range=2.5f;
  else if(mob.kind==HostileKind::Enderman)range=2.0f;
  else if(mob.kind==HostileKind::Slime||mob.kind==HostileKind::MagmaCube)range=0.8f+0.2f*static_cast<float>(mob.size);
  else if(vindicator||spiderMob||piglinBrute||piglin)range=1.5f;
  else if(smallBug)range=0.8f;
  if(distance<=range){
   if(mob.attackCooldown<=0.0f){
    int damage=3;
    if(wardenMob)damage=15;
    else if(ravager||elderGuardian)damage=8;
    else if(hoglin)damage=6;
    else if(piglinBrute||vindicator)damage=7;
    else if(mob.kind==HostileKind::WitherSkeleton)damage=5;
    else if(guardian||mob.kind==HostileKind::Enderman)damage=4;
    else if(mob.kind==HostileKind::Slime||mob.kind==HostileKind::MagmaCube)damage=static_cast<int>(mob.size);
    else if(smallBug||spiderMob)damage=2;
    SurvivalSystem::damage(survival,damage,&inventory,false,true);
    if(mob.kind==HostileKind::CaveSpider)SurvivalSystem::applyEffect(survival,StatusEffectKind::Poison,5.0f,0);
    if(mob.kind==HostileKind::WitherSkeleton)SurvivalSystem::applyEffect(survival,StatusEffectKind::Wither,8.0f,0);
    if(mob.kind==HostileKind::Husk)SurvivalSystem::drainHunger(survival,2);
    const float inv=distance>0.001f?1.0f/distance:0.0f;
    const float hitKnockback=wardenMob?6.0f:(ravager?5.0f:((hoglin||piglinBrute)?4.0f:(vindicator?3.0f:2.0f)));
    player.velocityX+=(distance>0.001f?dx*inv:0.0f)*hitKnockback;
    player.velocityZ+=(distance>0.001f?dz*inv:1.0f)*hitKnockback;
    if(hoglin)player.velocityY=std::max(player.velocityY,0.25f);
    mob.attackCooldown=ravager?1.8f:((mob.kind==HostileKind::Enderman||vindicator||spiderMob)?1.0f:1.25f);
    if(ravager)mob.primed=false;
   }
   continue;
  }
  if((mob.kind==HostileKind::Drowned||guardian)&&distance>0.001f){
   const float speed=guardian?2.4f:3.0f;
   const float nx=mob.x+dx/distance*speed*dt;
   const float nz=mob.z+dz/distance*speed*dt;
   const float vertical=std::max(-speed*dt,std::min(speed*dt,(player.y+0.6f)-(mob.y+0.6f)));
   const float ny=mob.y+vertical;
   const int bx=static_cast<int>(std::floor(nx)),by=static_cast<int>(std::floor(ny+0.6f)),bz=static_cast<int>(std::floor(nz));
   const ChunkPos destination{ChunkManager::chunkCoordinate(bx),ChunkManager::chunkCoordinate(bz)};
   const BlockId body=world.getBlock(bx,by,bz);
   if(world.findChunk(destination)&&(body==kWater||body==kAir)&&
      !BlockRegistry::defaults().get(body).solid){mob.x=nx;mob.y=ny;mob.z=nz;}
   continue;
  }
  if(distance>0.001f){
   float speed=2.2f;
   if(mob.kind==HostileKind::Ravager)speed=mob.primed?6.0f:2.6f;
   else if(smallBug)speed=3.1f;
   else if(piglin)speed=2.5f;
   else if(piglinBrute)speed=2.4f;
   else if(hoglin)speed=2.6f;
   else if(mob.kind==HostileKind::Vindicator)speed=2.9f;
   else if(pillager||mob.kind==HostileKind::Skeleton||mob.kind==HostileKind::Stray)speed=1.8f;
   else if(evoker||witch)speed=1.6f;
   else if(mob.kind==HostileKind::Enderman)speed=3.2f;
   else if(mob.kind==HostileKind::Slime||mob.kind==HostileKind::MagmaCube)speed=1.2f+0.3f*static_cast<float>(mob.size);
   else if(spiderMob)speed=2.8f;
   const float forwardX=dx/distance,forwardZ=dz/distance;
   const float probeDistance=std::max(0.55f,speed*dt*3.0f);
   const auto canStand=[&](float x,float z,float& feetY){
    const int bx=static_cast<int>(std::floor(x)),bz=static_cast<int>(std::floor(z));
    if(!world.findChunk({ChunkManager::chunkCoordinate(bx),ChunkManager::chunkCoordinate(bz)}))return false;
    return findSolidSurface(world,bx,bz,feetY)&&std::fabs(feetY-mob.y)<=1.05f;
   };
   float probeY=0.0f;
   const float nx=mob.x+forwardX*speed*dt,nz=mob.z+forwardZ*speed*dt;
   const int wallX=static_cast<int>(std::floor(mob.x+forwardX*0.55f));
   const int wallZ=static_cast<int>(std::floor(mob.z+forwardZ*0.55f));
   const int wallY=static_cast<int>(std::floor(mob.y+0.8f));
   const BlockId wallBlock=world.getBlock(wallX,wallY,wallZ);
   const bool wallAhead=BlockRegistry::defaults().get(wallBlock).solid;
   if(spiderMob&&wallAhead){
    const int climbHeadY=static_cast<int>(std::floor(mob.y+1.8f));
    const int currentX=static_cast<int>(std::floor(mob.x)),currentZ=static_cast<int>(std::floor(mob.z));
    const BlockId above=world.getBlock(currentX,climbHeadY,currentZ);
    if(!BlockRegistry::defaults().get(above).solid&&
       world.findChunk({ChunkManager::chunkCoordinate(wallX),ChunkManager::chunkCoordinate(wallZ)})){
     mob.x+=forwardX*speed*dt*0.35f;
     mob.z+=forwardZ*speed*dt*0.35f;
     mob.y+=speed*dt*0.85f;
     continue;
    }
   }
   if(spiderMob&&findSolidSurface(world,static_cast<int>(std::floor(nx)),static_cast<int>(std::floor(nz)),probeY)&&probeY<mob.y-1.05f){
    mob.y=std::max(probeY,mob.y-speed*dt*1.5f);
   }else if(canStand(mob.x+forwardX*probeDistance,mob.z+forwardZ*probeDistance,probeY)){
    float ny=0.0f;
    if(canStand(nx,nz,ny)){mob.x=nx;mob.z=nz;mob.y=ny;}
   }else{
    const float preferredSide=(mob.randomState&1U)?1.0f:-1.0f;
    const float sideSigns[]={preferredSide,-preferredSide};
    for(float side:sideSigns){
     const float sideX=-forwardZ*side,sideZ=forwardX*side;
     if(!canStand(mob.x+sideX*probeDistance,mob.z+sideZ*probeDistance,probeY))continue;
     const float sx=mob.x+sideX*speed*dt,sz=mob.z+sideZ*speed*dt;
     float ny=0.0f;
     if(canStand(sx,sz,ny)){mob.x=sx;mob.z=sz;mob.y=ny;break;}
    }
   }
  }
 }
 hostiles_.erase(std::remove_if(hostiles_.begin(),hostiles_.end(),[](const HostileMob& mob){return mob.health<=0;}),hostiles_.end());
 for(auto it=projectiles_.begin();it!=projectiles_.end();){
  bool consumed=false;
  constexpr int substeps=4;
  const float step=dt/static_cast<float>(substeps);
  for(int part=0;part<substeps&&!consumed;++part){
   if(it->kind==ProjectileKind::ShulkerBullet){
    const float tx=player.x-it->x,ty=(player.y+0.9f)-it->y,tz=player.z-it->z;
    const float targetLength=std::sqrt(tx*tx+ty*ty+tz*tz);
    const float currentLength=std::sqrt(it->velocityX*it->velocityX+it->velocityY*it->velocityY+it->velocityZ*it->velocityZ);
    if(targetLength>0.001f&&currentLength>0.001f){
     const float speed=std::max(4.0f,currentLength);
     const float blend=std::min(1.0f,step*1.8f);
     it->velocityX+=(tx/targetLength*speed-it->velocityX)*blend;
     it->velocityY+=(ty/targetLength*speed-it->velocityY)*blend;
     it->velocityZ+=(tz/targetLength*speed-it->velocityZ)*blend;
    }
   }
   if(it->kind!=ProjectileKind::GuardianBeam&&it->kind!=ProjectileKind::ElderGuardianBeam&&it->kind!=ProjectileKind::SonicBoom&&it->kind!=ProjectileKind::WindCharge&&it->kind!=ProjectileKind::LargeFireball&&it->kind!=ProjectileKind::ShulkerBullet&&it->kind!=ProjectileKind::WitherSkull)it->velocityY-=4.0f*step;
   it->x+=it->velocityX*step;it->y+=it->velocityY*step;it->z+=it->velocityZ*step;
   it->lifetime-=step;
   const BlockId block=world.getBlock(static_cast<int>(std::floor(it->x)),static_cast<int>(std::floor(it->y)),static_cast<int>(std::floor(it->z)));
   if(BlockRegistry::defaults().get(block).solid&&it->kind!=ProjectileKind::SonicBoom){
    if(it->kind==ProjectileKind::WindCharge){
     const float awayX=player.x-it->x,awayY=(player.y+0.9f)-it->y,awayZ=player.z-it->z;
     const float distance=std::sqrt(awayX*awayX+awayY*awayY+awayZ*awayZ);
     if(distance<4.0f&&distance>0.001f){
      player.velocityX+=awayX/distance*4.0f;
      player.velocityY+=awayY/distance*2.0f;
      player.velocityZ+=awayZ/distance*4.0f;
     }
    }
    if(it->kind==ProjectileKind::Fireball||it->kind==ProjectileKind::LargeFireball||it->kind==ProjectileKind::WitherSkull){
     const bool ghastBlast=it->kind==ProjectileKind::LargeFireball;
     const bool witherBlast=it->kind==ProjectileKind::WitherSkull;
     const int cx=static_cast<int>(std::floor(it->x)),cy=static_cast<int>(std::floor(it->y)),cz=static_cast<int>(std::floor(it->z));
     const float radius=ghastBlast?2.8f:(witherBlast?2.4f:1.6f);
     for(int by=cy-3;by<=cy+3;++by)for(int bz=cz-3;bz<=cz+3;++bz)for(int bx=cx-3;bx<=cx+3;++bx){
      const float ox=static_cast<float>(bx-cx)+0.5f,oy=static_cast<float>(by-cy)+0.5f,oz=static_cast<float>(bz-cz)+0.5f;
      const float d2=ox*ox+oy*oy+oz*oz;
      if(d2>radius*radius)continue;
      const BlockId target=world.getBlock(bx,by,bz);
      const auto& definition=BlockRegistry::defaults().get(target);
      if(target==kAir||!definition.solid)continue;
      const float strength=radius-std::sqrt(d2)-definition.blastResistance*0.12f;
      if(strength>0.0f&&world.findChunk({ChunkManager::chunkCoordinate(bx),ChunkManager::chunkCoordinate(bz)})){
       try{world.setBlock(bx,by,bz,kAir);}catch(...){}
      }
     }
     const float ex=it->x-player.x,ey=it->y-(player.y+0.9f),ez=it->z-player.z;
     const float distance=std::sqrt(ex*ex+ey*ey+ez*ez);
     if(distance<radius+0.8f){
      const int damage=ghastBlast?8:(witherBlast?8:4);
      SurvivalSystem::damage(survival,damage,&inventory,false,true);
      if(witherBlast)SurvivalSystem::applyEffect(survival,StatusEffectKind::Wither,8.0f,0);
      else SurvivalSystem::applyEffect(survival,StatusEffectKind::Burning,ghastBlast?6.0f:4.0f,0);
      const float horizontal=std::sqrt(ex*ex+ez*ez);
      if(horizontal>0.001f){player.velocityX-=ex/horizontal*2.0f;player.velocityZ-=ez/horizontal*2.0f;}
     }
    }
    if(it->kind==ProjectileKind::PoisonPotion||it->kind==ProjectileKind::SlownessPotion||it->kind==ProjectileKind::WeaknessPotion){
     const float splashX=it->x-player.x,splashY=it->y-(player.y+0.9f),splashZ=it->z-player.z;
     const float splashDistance=std::sqrt(splashX*splashX+splashY*splashY+splashZ*splashZ);
     if(splashDistance<3.5f){
      const float strength=std::max(0.25f,1.0f-splashDistance/3.5f);
      const float duration=7.0f*strength;
      if(it->kind==ProjectileKind::PoisonPotion)SurvivalSystem::applyEffect(survival,StatusEffectKind::Poison,duration,0);
      else if(it->kind==ProjectileKind::SlownessPotion)SurvivalSystem::applyEffect(survival,StatusEffectKind::Slowness,duration,0);
      else SurvivalSystem::applyEffect(survival,StatusEffectKind::Weakness,duration,0);
     }
    }
    consumed=true;break;
   }
   const float tx=it->x-player.x,tz=it->z-player.z,ty=it->y-(player.y+0.9f);
   if(tx*tx+tz*tz<=0.45f*0.45f&&std::fabs(ty)<=1.0f){
    switch(it->kind){
    case ProjectileKind::PoisonPotion:SurvivalSystem::applyEffect(survival,StatusEffectKind::Poison,7.0f,0);break;
    case ProjectileKind::SlownessPotion:SurvivalSystem::applyEffect(survival,StatusEffectKind::Slowness,7.0f,0);break;
    case ProjectileKind::WeaknessPotion:SurvivalSystem::applyEffect(survival,StatusEffectKind::Weakness,7.0f,0);break;
    case ProjectileKind::SlownessArrow:
     SurvivalSystem::damage(survival,2,&inventory,false,true);
     SurvivalSystem::applyEffect(survival,StatusEffectKind::Slowness,6.0f,0);break;
    case ProjectileKind::Trident:SurvivalSystem::damage(survival,4,&inventory,false,true);break;
    case ProjectileKind::CrossbowBolt:SurvivalSystem::damage(survival,4,&inventory,false,true);break;
    case ProjectileKind::EvokerBolt:
     SurvivalSystem::damage(survival,6,&inventory,false,true);
     SurvivalSystem::applyEffect(survival,StatusEffectKind::Weakness,3.0f,0);break;
    case ProjectileKind::GuardianBeam:SurvivalSystem::damage(survival,4,&inventory,false,true);break;
    case ProjectileKind::ElderGuardianBeam:SurvivalSystem::damage(survival,8,&inventory,false,true);break;
    case ProjectileKind::PoisonArrow:
     SurvivalSystem::damage(survival,2,&inventory,false,true);
     SurvivalSystem::applyEffect(survival,StatusEffectKind::Poison,6.0f,0);break;
    case ProjectileKind::Fireball:
     SurvivalSystem::damage(survival,4,&inventory,false,true);
     SurvivalSystem::applyEffect(survival,StatusEffectKind::Burning,4.0f,0);break;
    case ProjectileKind::LargeFireball:
     SurvivalSystem::damage(survival,8,&inventory,false,true);
     SurvivalSystem::applyEffect(survival,StatusEffectKind::Burning,6.0f,0);break;
    case ProjectileKind::SonicBoom:SurvivalSystem::damage(survival,12,&inventory,false,true);break;
    case ProjectileKind::WindCharge:break;
    case ProjectileKind::ShulkerBullet:
     SurvivalSystem::damage(survival,2,&inventory,false,true);
     SurvivalSystem::applyEffect(survival,StatusEffectKind::Levitation,5.0f,0);break;
    case ProjectileKind::WitherSkull:
     SurvivalSystem::damage(survival,8,&inventory,false,true);
     SurvivalSystem::applyEffect(survival,StatusEffectKind::Wither,8.0f,0);break;
    case ProjectileKind::Arrow:default:SurvivalSystem::damage(survival,2,&inventory,false,true);break;
    }
    const float len=std::sqrt(tx*tx+tz*tz);
    if(len>0.001f){
     const float impulse=it->kind==ProjectileKind::WindCharge?4.0f:(it->kind==ProjectileKind::SonicBoom?0.0f:1.25f);
     player.velocityX+=tx/len*impulse;player.velocityZ+=tz/len*impulse;
    }
    consumed=true;break;
   }
   if(it->lifetime<=0.0f||std::fabs(it->x-player.x)>48.0f||std::fabs(it->z-player.z)>48.0f)consumed=true;
  }
  if(consumed)it=projectiles_.erase(it);else ++it;
 }
}
bool EntityManager::hasHostileTarget(float ox,float oy,float oz,float dx,float dy,float dz,float reach)const noexcept{
 if(!std::isfinite(ox)||!std::isfinite(oy)||!std::isfinite(oz)||!std::isfinite(dx)||!std::isfinite(dy)||!std::isfinite(dz)||!std::isfinite(reach)||reach<=0.0f)return false;
 const float length=std::sqrt(dx*dx+dy*dy+dz*dz);if(length<0.0001f)return false;
 dx/=length;dy/=length;dz/=length;
 for(const auto& mob:hostiles_){
  const float tx=mob.x-ox,ty=(mob.y+0.9f)-oy,tz=mob.z-oz;
  const float along=tx*dx+ty*dy+tz*dz;
  if(along<0.0f||along>reach)continue;
  const float px=tx-along*dx,py=ty-along*dy,pz=tz-along*dz;
  const float targetRadius=(mob.kind==HostileKind::Enderman||mob.kind==HostileKind::Phantom)?0.75f:(mob.kind==HostileKind::Vex?0.65f:((mob.kind==HostileKind::Slime||mob.kind==HostileKind::MagmaCube)?0.35f+0.1f*static_cast<float>(mob.size):0.55f));
  if(px*px+py*py+pz*pz<=targetRadius*targetRadius)return true;
 }
 return false;
}
void EntityManager::dropHostileLoot(HostileMob& mob)noexcept{
 const auto& items=ItemRegistry::defaults();
 const std::uint16_t count=static_cast<std::uint16_t>(1U+(nextRandom(mob.randomState)&1U));
 if(mob.kind==HostileKind::Zombie||mob.kind==HostileKind::Husk||mob.kind==HostileKind::Drowned){
  spawnDrop(items.find("minecraft:rotten_flesh"),count,mob.x,mob.y+0.2f,mob.z);
  if(mob.kind==HostileKind::Drowned&&(nextRandom(mob.randomState)&3U)==0U)
   spawnDrop(items.find("minecraft:copper_ingot"),1,mob.x,mob.y+0.25f,mob.z);
 }else if(mob.kind==HostileKind::Skeleton||mob.kind==HostileKind::Stray){
  spawnDrop(items.find("minecraft:bone"),count,mob.x,mob.y+0.2f,mob.z);
  if((nextRandom(mob.randomState)&1U)!=0U)spawnDrop(items.find("minecraft:arrow"),1,mob.x,mob.y+0.25f,mob.z);
 }else if(mob.kind==HostileKind::Creeper)spawnDrop(items.find("minecraft:gunpowder"),count,mob.x,mob.y+0.2f,mob.z);
 else if(mob.kind==HostileKind::Witch){
  spawnDrop(items.find("minecraft:redstone"),count,mob.x,mob.y+0.2f,mob.z);
  if((nextRandom(mob.randomState)&1U)!=0U)spawnDrop(items.find("minecraft:glass_bottle"),1,mob.x,mob.y+0.25f,mob.z);
 }else if(mob.kind==HostileKind::Slime){
  spawnDrop(items.find("minecraft:slime_ball"),static_cast<std::uint16_t>(std::min<unsigned>(4U,mob.size)),mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::Enderman){
  spawnDrop(items.find("minecraft:ender_pearl"),1,mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::Phantom){
  spawnDrop(items.find("minecraft:phantom_membrane"),static_cast<std::uint16_t>(1U+(nextRandom(mob.randomState)&1U)),mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::Pillager){
  spawnDrop(items.find("minecraft:arrow"),count,mob.x,mob.y+0.2f,mob.z);
  if((nextRandom(mob.randomState)&1U)!=0U)spawnDrop(items.find("minecraft:crossbow"),1,mob.x,mob.y+0.25f,mob.z);
 }else if(mob.kind==HostileKind::Vindicator){
  if((nextRandom(mob.randomState)&1U)!=0U)spawnDrop(items.find("minecraft:emerald"),1,mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::Evoker){
  spawnDrop(items.find("minecraft:emerald"),static_cast<std::uint16_t>(1U+(nextRandom(mob.randomState)&1U)),mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::Guardian||mob.kind==HostileKind::ElderGuardian){
  spawnDrop(items.find("minecraft:prismarine_shard"),static_cast<std::uint16_t>(2U+(nextRandom(mob.randomState)&3U)),mob.x,mob.y+0.2f,mob.z);
  if(mob.kind==HostileKind::ElderGuardian)spawnDrop(items.find("minecraft:prismarine_crystals"),1,mob.x,mob.y+0.25f,mob.z);
 }else if(mob.kind==HostileKind::Ravager){
  if((nextRandom(mob.randomState)&1U)!=0U)spawnDrop(items.find("minecraft:saddle"),1,mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::WitherSkeleton){
  spawnDrop(items.find("minecraft:bone"),count,mob.x,mob.y+0.2f,mob.z);
  spawnDrop(items.find("minecraft:coal"),count,mob.x,mob.y+0.25f,mob.z);
  if((nextRandom(mob.randomState)&31U)==0U)spawnDrop(items.find("minecraft:wither_skeleton_skull"),1,mob.x,mob.y+0.3f,mob.z);
 }else if(mob.kind==HostileKind::Bogged){
  spawnDrop(items.find("minecraft:bone"),count,mob.x,mob.y+0.2f,mob.z);
  spawnDrop(items.find("minecraft:arrow"),count,mob.x,mob.y+0.25f,mob.z);
 }else if(mob.kind==HostileKind::Piglin){
  spawnDrop(items.find("minecraft:gold_nugget"),static_cast<std::uint16_t>(1U+(nextRandom(mob.randomState)&3U)),mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::PiglinBrute){
  spawnDrop(items.find("minecraft:gold_ingot"),1,mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::Hoglin){
  spawnDrop(items.find("minecraft:porkchop"),static_cast<std::uint16_t>(2U+(nextRandom(mob.randomState)&3U)),mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::Zoglin||mob.kind==HostileKind::ZombieVillager){
  spawnDrop(items.find("minecraft:rotten_flesh"),count,mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::MagmaCube){
  if(mob.size==1U)spawnDrop(items.find("minecraft:magma_cream"),static_cast<std::uint16_t>(1U+(nextRandom(mob.randomState)&1U)),mob.x,mob.y+0.2f,mob.z);
  return;
 }else if(mob.kind==HostileKind::Shulker){
  if((nextRandom(mob.randomState)&1U)==0U)spawnDrop(items.find("minecraft:shulker_shell"),1,mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::Wither){
  spawnDrop(items.find("minecraft:nether_star"),1,mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::Blaze){
  spawnDrop(items.find("minecraft:blaze_rod"),static_cast<std::uint16_t>(1U+(nextRandom(mob.randomState)&1U)),mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::Ghast){
  spawnDrop(items.find("minecraft:ghast_tear"),1,mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::Breeze){
  spawnDrop(items.find("minecraft:breeze_rod"),1,mob.x,mob.y+0.2f,mob.z);
 }else if(mob.kind==HostileKind::Vex||mob.kind==HostileKind::Silverfish||mob.kind==HostileKind::Endermite){
  return;
 }else{
  spawnDrop(items.find("minecraft:string"),count,mob.x,mob.y+0.2f,mob.z);
  if((nextRandom(mob.randomState)&3U)==0U)spawnDrop(items.find("minecraft:spider_eye"),1,mob.x,mob.y+0.25f,mob.z);
 }
}
bool EntityManager::attackHostileTarget(float ox,float oy,float oz,float dx,float dy,float dz,float reach,int damage,float knockback)noexcept{
 if(damage<=0||!std::isfinite(knockback)||knockback<0.0f||knockback>8.0f||!std::isfinite(ox)||!std::isfinite(oy)||!std::isfinite(oz)||
    !std::isfinite(dx)||!std::isfinite(dy)||!std::isfinite(dz)||!std::isfinite(reach)||reach<=0.0f)return false;
 const float length=std::sqrt(dx*dx+dy*dy+dz*dz);if(length<0.0001f)return false;
 dx/=length;dy/=length;dz/=length;
 auto target=hostiles_.end();float nearest=reach+1.0f;
 for(auto it=hostiles_.begin();it!=hostiles_.end();++it){
  const float tx=it->x-ox,ty=(it->y+0.9f)-oy,tz=it->z-oz;
  const float along=tx*dx+ty*dy+tz*dz;
  if(along<0.0f||along>reach||along>=nearest)continue;
  const float px=tx-along*dx,py=ty-along*dy,pz=tz-along*dz;
  const float targetRadius=(it->kind==HostileKind::Enderman||it->kind==HostileKind::Phantom)?0.75f:(it->kind==HostileKind::Vex?0.65f:((it->kind==HostileKind::Slime||it->kind==HostileKind::MagmaCube)?0.35f+0.1f*static_cast<float>(it->size):0.55f));
  if(px*px+py*py+pz*pz<=targetRadius*targetRadius){nearest=along;target=it;}
 }
 if(target==hostiles_.end())return false;
 if(target->kind==HostileKind::Piglin)target->primed=true;
 if(target->kind==HostileKind::Enderman||target->kind==HostileKind::Warden||target->kind==HostileKind::Wither){
  target->primed=true;
  target->knockbackX=0.0f;target->knockbackZ=0.0f;
 }else{
  const float awayX=target->x-ox,awayZ=target->z-oz;
  const float horizontal=std::sqrt(awayX*awayX+awayZ*awayZ);
  if(horizontal>0.001f){
   target->knockbackX=std::max(-8.0f,std::min(8.0f,target->knockbackX+awayX/horizontal*knockback));
   target->knockbackZ=std::max(-8.0f,std::min(8.0f,target->knockbackZ+awayZ/horizontal*knockback));
  }
 }
 target->health=std::max(0,target->health-damage);
 if(target->health==0){
  HostileMob defeated=*target;
  hostiles_.erase(target);
  if((defeated.kind==HostileKind::Slime||defeated.kind==HostileKind::MagmaCube)&&defeated.size>1U){
   const std::uint8_t childSize=static_cast<std::uint8_t>(defeated.size/2U);
   const std::uint32_t childCount=2U+(nextRandom(defeated.randomState)&1U);
   for(std::uint32_t child=0;child<childCount&&hostiles_.size()<kMaxHostiles;++child){
    const float offset=(child%2U==0U?0.25f:-0.25f);
    if(spawnHostile(defeated.kind,defeated.x+offset,defeated.y,defeated.z-offset,defeated.randomState+child+1U)){
     hostiles_.back().size=childSize;
     hostiles_.back().health=static_cast<int>(childSize*childSize);
    }
   }
  }else dropHostileLoot(defeated);
 }
 return true;
}
bool EntityManager::attackHostileTargetWithItem(float ox,float oy,float oz,float dx,float dy,float dz,ItemId weapon)noexcept{
 const auto& definition=ItemRegistry::defaults().get(weapon);
 if(!definition.hasFlag(ItemWeapon)&&!definition.hasFlag(ItemTool))return false;
 const ItemCombatProfile profile=ItemRegistry::defaults().combatProfile(weapon);
 return attackHostileTarget(ox,oy,oz,dx,dy,dz,profile.reach,profile.damage,profile.knockback);
}
bool EntityManager::collectNearbyDrops(Inventory& inventory,float x,float y,float z,float radius)noexcept{
 if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||!std::isfinite(radius)||radius<=0.0f)return false;
 bool collected=false;const float radius2=radius*radius;
 for(auto it=drops_.begin();it!=drops_.end();){
  const float dx=it->x-x,dy=it->y-y,dz=it->z-z;
  if(it->pickupDelay<=0.001f&&dx*dx+dy*dy+dz*dz<=radius2){
   const std::uint16_t moved=inventory.addUpTo(it->item,it->count);
   if(moved){collected=true;it->count=static_cast<std::uint16_t>(it->count-moved);}
   if(it->count==0){it=drops_.erase(it);continue;}
  }
  ++it;
 }
 return collected;
}
bool EntityManager::spawnDrop(ItemId item,std::uint16_t count,float x,float y,float z,float velocityY)noexcept{
 const auto& definition=ItemRegistry::defaults().get(item);
 if(definition.id==kInvalidItem||count==0||count>definition.maxStackSize||
    !std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||!std::isfinite(velocityY))return false;
 try{drops_.push_back({x,y,z,item,count,0.5f,velocityY,0.0f});return true;}
 catch(...){return false;}
}
bool EntityManager::restoreDrops(const std::vector<ItemDrop>& drops)noexcept{
 if(drops.size()>4096U)return false;
 for(const auto& drop:drops){
  const auto& definition=ItemRegistry::defaults().get(drop.item);
  if(definition.id==kInvalidItem||drop.count==0||drop.count>definition.maxStackSize||
     !std::isfinite(drop.x)||!std::isfinite(drop.y)||!std::isfinite(drop.z)||
     !std::isfinite(drop.pickupDelay)||drop.pickupDelay<0.0f||drop.pickupDelay>3600.0f||
     !std::isfinite(drop.velocityY)||drop.velocityY < -18.0f||drop.velocityY > 18.0f||
     !std::isfinite(drop.rotation)||drop.rotation<0.0f||drop.rotation>=360.0f)return false;
 }
 try{drops_=drops;return true;}catch(...){return false;}
}
void EntityManager::update(const ChunkManager& world,float dt){
 spawnForChunks(world);
 for(auto it=considered_.begin();it!=considered_.end();){
  if(!world.findChunk(*it))it=considered_.erase(it);else ++it;
 }
 dt=std::max(0.0f,std::min(dt,0.1f));
 for(auto& drop:drops_){
  drop.pickupDelay=std::max(0.0f,drop.pickupDelay-dt);
  drop.rotation=std::fmod(drop.rotation+dt*90.0f,360.0f);
  drop.velocityY=std::max(-18.0f,drop.velocityY-20.0f*dt);
  drop.y+=drop.velocityY*dt;
  const int bx=static_cast<int>(std::floor(drop.x));
  const int by=static_cast<int>(std::floor(drop.y-0.10f));
  const int bz=static_cast<int>(std::floor(drop.z));
  const BlockId under=world.getBlock(bx,by,bz);
  if(BlockRegistry::defaults().get(under).solid){
   const float floorY=static_cast<float>(by)+1.12f;
   if(drop.y<floorY){drop.y=floorY;drop.velocityY=0.0f;}
  }
 }
 for(auto& animal:animals_){
  const float knockbackSpeed=std::sqrt(animal.knockbackX*animal.knockbackX+animal.knockbackZ*animal.knockbackZ);
  if(knockbackSpeed>0.001f){
   const float nx=animal.x+animal.knockbackX*dt;
   const float nz=animal.z+animal.knockbackZ*dt;
   const int bx=static_cast<int>(std::floor(nx)),bz=static_cast<int>(std::floor(nz));
   float ny=0.0f;
   if(world.findChunk({ChunkManager::chunkCoordinate(bx),ChunkManager::chunkCoordinate(bz)})){
    if(findSolidSurface(world,bx,bz,ny)&&std::fabs(ny-animal.y)<=1.05f)animal.y=ny;
    animal.x=nx;animal.z=nz;
   }else{
    animal.knockbackX=0.0f;animal.knockbackZ=0.0f;
   }
   const float damping=std::max(0.0f,1.0f-6.0f*dt);
   animal.knockbackX*=damping;animal.knockbackZ*=damping;
   continue;
  }
  animal.thinkTimer-=dt;
  if(animal.thinkTimer<=0.0f){
   const std::uint32_t r=nextRandom(animal.randomState);
   animal.yaw=static_cast<float>(r%36000U)/100.0f;
   animal.thinkTimer=2.0f+static_cast<float>((r>>8U)%50U)/10.0f;
   animal.walkTimer=((r>>16U)%4U)==0U?0.0f:1.0f+static_cast<float>((r>>20U)%30U)/10.0f;
  }
  if(animal.walkTimer<=0.0f)continue;
  const float radians=animal.yaw*0.017453292519943295f;
  const float distance=1.1f*dt;
  const float nx=animal.x+std::sin(radians)*distance;
  const float nz=animal.z+std::cos(radians)*distance;
  const int bx=static_cast<int>(std::floor(nx)),bz=static_cast<int>(std::floor(nz));
  if(!world.findChunk({ChunkManager::chunkCoordinate(bx),ChunkManager::chunkCoordinate(bz)})){
   animal.walkTimer=0.0f;continue;
  }
  float ny=0.0f;
  if(!findGrassSurface(world,bx,bz,ny)||std::fabs(ny-animal.y)>1.05f){
   animal.walkTimer=0.0f;continue;
  }
  animal.x=nx;animal.z=nz;animal.y=ny;animal.walkTimer=std::max(0.0f,animal.walkTimer-dt);
 }
 animals_.erase(std::remove_if(animals_.begin(),animals_.end(),[&world](const AnimalEntity& a){
  const int x=static_cast<int>(std::floor(a.x)),z=static_cast<int>(std::floor(a.z));
  return !world.findChunk({ChunkManager::chunkCoordinate(x),ChunkManager::chunkCoordinate(z)});
 }),animals_.end());
}
} // namespace voxelcraft
