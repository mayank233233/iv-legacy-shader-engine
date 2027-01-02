#pragma once
#include "voxelcraft/player.hpp"

namespace voxelcraft {
struct MiningResult {
    bool active = false;
    bool completed = false;
    bool shouldDrop = false;
    BlockId block = kAir;
    int x = 0, y = 0, z = 0;
    float progress = 0.0f;
};

class MiningSystem {
public:
    // Progress is continuous in seconds. A matching preferred tool mines four
    // times faster; blocks requiring a correct tool still break without one,
    // but do not produce their normal item drop.
    MiningResult update(const RaycastHit& target, float deltaSeconds,
                        bool creative, ToolType tool = ToolType::None,
                        float toolSpeed = 4.0f) noexcept;
    void reset() noexcept;
    float progress() const noexcept { return progress_; }
private:
    bool hasTarget_ = false;
    BlockId block_ = kAir;
    int x_ = 0, y_ = 0, z_ = 0;
    float progress_ = 0.0f;
};
} // namespace voxelcraft
