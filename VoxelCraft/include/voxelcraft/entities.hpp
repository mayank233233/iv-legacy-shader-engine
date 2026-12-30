#pragma once
#include "voxelcraft/world.hpp"
#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>
namespace voxelcraft {
enum class AnimalKind:std::uint8_t{Sheep=0,Pig=1,Cow=2};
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
 bool hasTarget(float ox,float oy,float oz,float dx,float dy,float dz,float reach)const noexcept;
 bool attackTarget(float ox,float oy,float oz,float dx,float dy,float dz,float reach,int damage)noexcept;
 const std::vector<AnimalEntity>& animals()const noexcept{return animals_;}
 std::size_t size()const noexcept{return animals_.size();}
 void clear()noexcept{animals_.clear();considered_.clear();}
private:
 static std::uint32_t nextRandom(std::uint32_t& state)noexcept;
 bool findGrassSurface(const ChunkManager& world,int x,int z,float& feetY)const noexcept;
 void spawnForChunks(const ChunkManager& world);
 std::vector<AnimalEntity> animals_;
 std::set<ChunkPos> considered_;
};
} // namespace voxelcraft
