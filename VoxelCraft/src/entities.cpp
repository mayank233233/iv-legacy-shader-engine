#include "voxelcraft/entities.hpp"
#include "voxelcraft/block.hpp"
#include "voxelcraft/item_catalog.hpp"
#include "voxelcraft/player.hpp"
#include <algorithm>
#include <cmath>
namespace voxelcraft {
namespace { constexpr std::size_t kMaxAnimals=24; }
std::uint32_t EntityManager::nextRandom(std::uint32_t& s)noexcept{
 s^=s<<13U;s^=s>>17U;s^=s<<5U;return s;
}
bool EntityManager::findGrassSurface(const ChunkManager& world,int x,int z,float& feetY)const noexcept{
 for(int y=static_cast<int>(world.sectionCount())*16-2;y>=0;--y){
  const BlockId id=world.getBlock(x,y,z);
  if(id==kAir)continue;
  if(id!=kGrass)return false;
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
bool EntityManager::attackTarget(float ox,float oy,float oz,float dx,float dy,float dz,float reach,int damage)noexcept{
 if(damage<=0)return false;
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
 target->health=std::max(0,target->health-damage);
 if(target->health==0){
  const auto& registry=ItemRegistry::defaults();
  const char* meat=target->kind==AnimalKind::Sheep?"minecraft:mutton":
                   target->kind==AnimalKind::Pig?"minecraft:porkchop":"minecraft:beef";
  const ItemId item=registry.find(meat);
  if(item!=kInvalidItem){
   const std::uint16_t count=static_cast<std::uint16_t>(1U+(nextRandom(target->randomState)&1U));
   drops_.push_back({target->x,target->y+0.15f,target->z,item,count,0.5f});
  }
  animals_.erase(target);
 }
 return true;
}
bool EntityManager::collectNearbyDrops(Inventory& inventory,float x,float y,float z,float radius)noexcept{
 if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||!std::isfinite(radius)||radius<=0.0f)return false;
 bool collected=false;const float radius2=radius*radius;
 for(auto it=drops_.begin();it!=drops_.end();){
  const float dx=it->x-x,dy=it->y-y,dz=it->z-z;
  if(it->pickupDelay<=0.001f&&dx*dx+dy*dy+dz*dz<=radius2&&inventory.add(it->item,it->count)){
   collected=true;it=drops_.erase(it);
  }else ++it;
 }
 return collected;
}
bool EntityManager::spawnDrop(ItemId item,std::uint16_t count,float x,float y,float z,float velocityY)noexcept{
 if(item==kInvalidItem||count==0||!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||!std::isfinite(velocityY))return false;
 try{drops_.push_back({x,y,z,item,count,0.5f,velocityY,0.0f});return true;}
 catch(...){return false;}
}
bool EntityManager::spawnProjectile(ItemId item,float x,float y,float z,float dx,float dy,float dz,float speed,int damage)noexcept{
 if(item==kInvalidItem||damage<=0||!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||
    !std::isfinite(dx)||!std::isfinite(dy)||!std::isfinite(dz)||!std::isfinite(speed)||speed<=0.0f)return false;
 const float length=std::sqrt(dx*dx+dy*dy+dz*dz);
 if(length<0.0001f)return false;
 try{
  projectiles_.push_back({x,y,z,dx/length*speed,dy/length*speed,dz/length*speed,0.0f,damage,item});
  return true;
 }catch(...){return false;}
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
 for(auto it=projectiles_.begin();it!=projectiles_.end();){
  it->age+=dt;
  it->velocityY-=3.0f*dt;
  const float nx=it->x+it->velocityX*dt,ny=it->y+it->velocityY*dt,nz=it->z+it->velocityZ*dt;
  const float dx=nx-it->x,dy=ny-it->y,dz=nz-it->z;
  const float distance=std::sqrt(dx*dx+dy*dy+dz*dz);
  bool remove=it->age>10.0f;
  if(!remove&&distance>0.0001f){
   const float inv=1.0f/distance;
   const RaycastHit obstruction=PlayerPhysics::raycast(world,it->x,it->y,it->z,dx*inv,dy*inv,dz*inv,distance);
   if(obstruction.hit&&obstruction.distance<=distance)remove=true;
   else if(attackTarget(it->x,it->y,it->z,dx*inv,dy*inv,dz*inv,distance+0.35f,it->damage))remove=true;
  }
  if(remove)it=projectiles_.erase(it);
  else{it->x=nx;it->y=ny;it->z=nz;++it;}
 }
 for(auto& animal:animals_){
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
  animal.x=nx;animal.z=nz;animal.y=ny;animal.walkTimer-=dt;
 }
 animals_.erase(std::remove_if(animals_.begin(),animals_.end(),[&world](const AnimalEntity& a){
  const int x=static_cast<int>(std::floor(a.x)),z=static_cast<int>(std::floor(a.z));
  return !world.findChunk({ChunkManager::chunkCoordinate(x),ChunkManager::chunkCoordinate(z)});
 }),animals_.end());
}
} // namespace voxelcraft
