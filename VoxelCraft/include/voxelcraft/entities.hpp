#pragma once
#include "voxelcraft/world.hpp"
#include "voxelcraft/inventory.hpp"
#include "voxelcraft/player.hpp"
#include "voxelcraft/survival.hpp"
#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>
namespace voxelcraft {
enum class AnimalKind:std::uint8_t{Sheep=0,Pig=1,Cow=2};
enum class HostileKind:std::uint8_t{Zombie=0,Skeleton=1,Creeper=2,Spider=3,CaveSpider=4,Witch=5,Drowned=6,Husk=7,Stray=8,Slime=9,Enderman=10,Phantom=11,Pillager=12,Vindicator=13,Evoker=14,Guardian=15,ElderGuardian=16,Ravager=17,Vex=18,Blaze=19,Ghast=20,Warden=21,Breeze=22,MagmaCube=23,Bogged=24,WitherSkeleton=25,Piglin=26,PiglinBrute=27,Hoglin=28,Zoglin=29,ZombieVillager=30,Silverfish=31,Endermite=32,Shulker=33,Wither=34};
enum class ProjectileKind:std::uint8_t{Arrow=0,PoisonPotion=1,SlownessArrow=2,Trident=3,SlownessPotion=4,WeaknessPotion=5,CrossbowBolt=6,EvokerBolt=7,GuardianBeam=8,ElderGuardianBeam=9,Fireball=10,LargeFireball=11,SonicBoom=12,WindCharge=13,PoisonArrow=14,ShulkerBullet=15,WitherSkull=16};
struct ItemDrop{float x=0.0f,y=0.0f,z=0.0f;ItemId item=kInvalidItem;std::uint16_t count=0;float pickupDelay=0.5f;float velocityY=0.0f;float rotation=0.0f;};
struct AnimalEntity{
 float x=0.0f,y=0.0f,z=0.0f;
 float yaw=0.0f;
 int health=10;
 float thinkTimer=0.0f;
 float walkTimer=0.0f;
 float knockbackX=0.0f;
 float knockbackZ=0.0f;
 std::uint32_t randomState=1;
 AnimalKind kind=AnimalKind::Sheep;
};
struct HostileMob{
 float x=0.0f,y=0.0f,z=0.0f;
 float yaw=0.0f;
 int health=20;
 float attackCooldown=0.0f;
 float fuseTimer=0.0f;
 float burningTimer=0.0f;
 float knockbackX=0.0f,knockbackZ=0.0f;
 std::uint32_t randomState=1;
 HostileKind kind=HostileKind::Zombie;
 bool primed=false;
 std::uint8_t size=1;
};
struct MobProjectile{
 float x=0.0f,y=0.0f,z=0.0f;
 float velocityX=0.0f,velocityY=0.0f,velocityZ=0.0f;
 float lifetime=0.0f;
 ProjectileKind kind=ProjectileKind::Arrow;
};
class EntityManager{
public:
 void update(const ChunkManager& world,float deltaSeconds);
 bool spawnDrop(ItemId item,std::uint16_t count,float x,float y,float z,float velocityY=2.5f)noexcept;
 bool restoreDrops(const std::vector<ItemDrop>& drops)noexcept;
 bool restoreAnimals(const std::vector<AnimalEntity>& animals)noexcept;
 bool spawnHostile(HostileKind kind,float x,float y,float z,std::uint32_t seed=1U)noexcept;
 bool restoreHostiles(const std::vector<HostileMob>& hostiles)noexcept;
 bool restoreProjectiles(const std::vector<MobProjectile>& projectiles)noexcept;
 void updateHostiles(ChunkManager& world,float deltaSeconds,PlayerState& player,
                     SurvivalState& survival,Inventory& inventory)noexcept;
 bool hasHostileTarget(float ox,float oy,float oz,float dx,float dy,float dz,float reach)const noexcept;
 bool attackHostileTarget(float ox,float oy,float oz,float dx,float dy,float dz,float reach,int damage,float knockback=3.2f)noexcept;
 bool attackHostileTargetWithItem(float ox,float oy,float oz,float dx,float dy,float dz,ItemId weapon)noexcept;
 bool hasTarget(float ox,float oy,float oz,float dx,float dy,float dz,float reach)const noexcept;
 bool attackTarget(float ox,float oy,float oz,float dx,float dy,float dz,float reach,int damage,float knockback=3.0f)noexcept;
 bool attackTargetWithItem(float ox,float oy,float oz,float dx,float dy,float dz,ItemId weapon)noexcept;
 bool collectNearbyDrops(Inventory& inventory,float x,float y,float z,float radius=1.5f)noexcept;
 const std::vector<ItemDrop>& drops()const noexcept{return drops_;}
 const std::vector<AnimalEntity>& animals()const noexcept{return animals_;}
 const std::vector<HostileMob>& hostiles()const noexcept{return hostiles_;}
 const std::vector<MobProjectile>& projectiles()const noexcept{return projectiles_;}
 std::size_t size()const noexcept{return animals_.size();}
 void clear()noexcept{animals_.clear();hostiles_.clear();projectiles_.clear();drops_.clear();considered_.clear();hostileSpawnTimer_=0.0f;}
private:
 static std::uint32_t nextRandom(std::uint32_t& state)noexcept;
 bool findGrassSurface(const ChunkManager& world,int x,int z,float& feetY)const noexcept;
 bool findSolidSurface(const ChunkManager& world,int x,int z,float& feetY)const noexcept;
 bool findWaterSurface(const ChunkManager& world,int x,int z,float& feetY)const noexcept;
 void spawnHostilesNear(const ChunkManager& world,float playerX,float playerY,float playerZ)noexcept;
 void dropHostileLoot(HostileMob& mob)noexcept;
 void spawnForChunks(const ChunkManager& world);
 std::vector<AnimalEntity> animals_;
 std::vector<HostileMob> hostiles_;
 std::vector<MobProjectile> projectiles_;
 float hostileSpawnTimer_=0.0f;
 std::uint32_t hostileRandomState_=0xA341316CU;
 std::vector<ItemDrop> drops_;
 std::set<ChunkPos> considered_;
};
} // namespace voxelcraft
