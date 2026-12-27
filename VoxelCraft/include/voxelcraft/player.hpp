#pragma once
#include "voxelcraft/world.hpp"

namespace voxelcraft {
struct PlayerState {
    float x = 0.5f;
    float y = 4.0f; // feet position
    float z = 0.5f;
    float velocityX = 0.0f;
    float velocityY = 0.0f;
    float velocityZ = 0.0f;
    float radius = 0.30f;
    float height = 1.80f;
    bool onGround = false;
};

struct RaycastHit {
    bool hit = false;
    BlockId block = kAir;
    int x = 0, y = 0, z = 0;
    int previousX = 0, previousY = 0, previousZ = 0;
    int normalX = 0, normalY = 0, normalZ = 0;
    float distance = 0.0f;
};

class PlayerPhysics {
public:
    static void step(PlayerState& player, const ChunkManager& world, float deltaSeconds, bool jump = false);
    static bool intersectsSolid(const PlayerState& player, const ChunkManager& world) noexcept;
    static RaycastHit raycast(const ChunkManager& world,
        float originX, float originY, float originZ,
        float directionX, float directionY, float directionZ,
        float maxDistance);
};
} // namespace voxelcraft
