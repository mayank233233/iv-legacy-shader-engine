#pragma once
#include "voxelcraft/inventory.hpp"
namespace voxelcraft {
struct SurvivalState{
 int health=20;
 int hunger=20;
 float saturation=5.0f;
 bool creative=false;
 float hungerTimer=0.0f;
 float healthTimer=0.0f;
 bool alive()const noexcept{return creative||health>0;}
};
class SurvivalSystem{
public:
 static void update(SurvivalState& state,float dt,bool moving)noexcept;
 static void damage(SurvivalState& state,int amount,Inventory* inventory=nullptr,bool shieldBlocking=false,bool incomingFromFront=true)noexcept;
 static bool eatApple(SurvivalState& state,Inventory& inventory)noexcept;
 static bool eatSelectedFood(SurvivalState& state,Inventory& inventory)noexcept;
 static void respawn(SurvivalState& state)noexcept;
};
} // namespace voxelcraft
