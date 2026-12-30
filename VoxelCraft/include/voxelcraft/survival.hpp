#pragma once
#include "voxelcraft/inventory.hpp"
#include <array>
#include <cstdint>
namespace voxelcraft {
enum class StatusEffectKind:std::uint8_t{Poison=0,Slowness=1,Weakness=2,Regeneration=3,Burning=4,Wither=5,Levitation=6};
constexpr std::size_t kStatusEffectSlots=7;
struct StatusEffectState{
 StatusEffectKind kind=StatusEffectKind::Poison;
 std::uint8_t amplifier=0;
 float duration=0.0f;
 float tickTimer=0.0f;
 bool active()const noexcept{return duration>0.0f;}
};
struct SurvivalState{
 int health=20;
 int hunger=20;
 float saturation=5.0f;
 bool creative=false;
 float hungerTimer=0.0f;
 float healthTimer=0.0f;
 std::array<StatusEffectState,kStatusEffectSlots> effects{};
 bool alive()const noexcept{return creative||health>0;}
};
class SurvivalSystem{
public:
 static void update(SurvivalState& state,float dt,bool moving)noexcept;
 static void damage(SurvivalState& state,int amount,Inventory* inventory=nullptr,bool shieldBlocking=false,bool incomingFromFront=true)noexcept;
 static bool applyEffect(SurvivalState& state,StatusEffectKind kind,float duration,std::uint8_t amplifier=0)noexcept;
 static bool hasEffect(const SurvivalState& state,StatusEffectKind kind)noexcept;
 static float movementMultiplier(const SurvivalState& state)noexcept;
 static int modifyAttackDamage(const SurvivalState& state,int baseDamage)noexcept;
 static void drainHunger(SurvivalState& state,int amount)noexcept;
 static bool eatApple(SurvivalState& state,Inventory& inventory)noexcept;
 static bool eatSelectedFood(SurvivalState& state,Inventory& inventory)noexcept;
 static void respawn(SurvivalState& state)noexcept;
};
} // namespace voxelcraft
