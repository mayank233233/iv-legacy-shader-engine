#pragma once
#include "voxelcraft/world.hpp"
#include "voxelcraft/inventory.hpp"
#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>
namespace voxelcraft {
enum class AnimalKind:std::uint8_t{Sheep=0,Pig=1,Cow=2};
struct ItemDrop{float x=0.0f,y=0.0f,z=0.0f;ItemId item=kInvalidItem;std::uint16_t count=0;float pickupDelay=0.5f;float velocityY=0.0f;float rotation=0.0f;};
struct ProjectileEntity{float x=0.0f,y=0.0f,z=0.0f;float velocityX=0.0f,velocityY=0.0f,velocityZ=0.0f;float age=0.0f;int damage=1;ItemId item=kInvalidItem;};
struct AnimalEntity{
 float x=0.0f,y=0.0f,z=0.0f;
 float yaw=0.0f;
 int health=10;
 float thinkTimer=0.0f;
 float walkTimer=0.0f;
 std::uint32_t randomState=1;
 AnimalKind kind=AnimalKind::Sheep;
};
class EntityManager{
public:
 void update(const ChunkManager& world,float deltaSeconds);
 bool spawnDrop(ItemId item,std::uint16_t count,float x,float y,float z,float velocityY=2.5f)noexcept;
 bool spawnProjectile(ItemId item,float x,float y,float z,float dx,float dy,float dz,float speed,int damage)noexcept;
 bool hasTarget(float ox,float oy,float oz,float dx,float dy,float dz,float reach)const noexcept;
 bool attackTarget(float ox,float oy,float oz,float dx,float dy,float dz,float reach,int damage)noexcept;
 bool collectNearbyDrops(Inventory& inventory,float x,float y,float z,float radius=1.5f)noexcept;
 const std::vector<ItemDrop>& drops()const noexcept{return drops_;}
 const std::vector<ProjectileEntity>& projectiles()const noexcept{return projectiles_;}
 const std::vector<AnimalEntity>& animals()const noexcept{return animals_;}
 std::size_t size()const noexcept{return animals_.size();}
 void clear()noexcept{animals_.clear();drops_.clear();projectiles_.clear();considered_.clear();}
private:
 static std::uint32_t nextRandom(std::uint32_t& state)noexcept;
 bool findGrassSurface(const ChunkManager& world,int x,int z,float& feetY)const noexcept;
 void spawnForChunks(const ChunkManager& world);
 std::vector<AnimalEntity> animals_;
 std::vector<ItemDrop> drops_;
 std::vector<ProjectileEntity> projectiles_;
 std::set<ChunkPos> considered_;
};
} // namespace voxelcraft
