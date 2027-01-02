#include "voxelcraft/mining.hpp"
#include <algorithm>
#include <cmath>

namespace voxelcraft {
void MiningSystem::reset() noexcept {
    hasTarget_ = false;
    block_ = kAir;
    x_ = y_ = z_ = 0;
    progress_ = 0.0f;
}

MiningResult MiningSystem::update(const RaycastHit& target, float dt,
                                  bool creative, ToolType tool, float toolSpeed) noexcept {
    MiningResult result{};
    if (!target.hit || !std::isfinite(dt) || dt <= 0.0f) {
        if (!target.hit) reset();
        return result;
    }
    const auto& definition = BlockRegistry::defaults().get(target.block);
    if (target.block == kAir || definition.hardness < 0.0f ||
        !std::isfinite(definition.hardness)) {
        reset();
        return result;
    }
    if (creative) {
        result.active = true;
        result.completed = true;
        result.shouldDrop = false;
        result.block = target.block;
        result.x = target.x; result.y = target.y; result.z = target.z;
        result.progress = 1.0f;
        reset();
        return result;
    }
    if (definition.hardness == 0.0f) {
        result.active = true;
        result.completed = true;
        result.shouldDrop = !definition.requiresCorrectTool;
        result.block = target.block;
        result.x = target.x; result.y = target.y; result.z = target.z;
        result.progress = 1.0f;
        reset();
        return result;
    }
    if (!hasTarget_ || block_ != target.block || x_ != target.x ||
        y_ != target.y || z_ != target.z) {
        hasTarget_ = true;
        block_ = target.block;
        x_ = target.x; y_ = target.y; z_ = target.z;
        progress_ = 0.0f;
    }
    const bool correctTool = definition.preferredTool != ToolType::None &&
                             tool == definition.preferredTool;
    const float speed = correctTool && std::isfinite(toolSpeed) && toolSpeed > 0.0f
                      ? toolSpeed : 1.0f;
    // Hardness is expressed in the prototype's vanilla-style scale: at 20
    // ticks/second, base progress is 1 / (hardness * 30) per tick.
    progress_ = std::min(1.0f, progress_ + dt * speed /
                        (definition.hardness * 1.5f));
    result.active = true;
    result.completed = progress_ >= 1.0f;
    result.shouldDrop = result.completed &&
                        (!definition.requiresCorrectTool || correctTool);
    result.block = target.block;
    result.x = target.x; result.y = target.y; result.z = target.z;
    result.progress = progress_;
    if (result.completed) reset();
    return result;
}
} // namespace voxelcraft
