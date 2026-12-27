#include "voxelcraft/block.hpp"

namespace voxelcraft {
namespace {
const std::array<BlockDefinition, 6> kBlocks{{
    {kAir, "air", false, false, RenderLayer::Translucent, 0, 0, {{0,0,0,0}}, {{0,0,0,0,0,0}}},
    {kStone, "stone", true, true, RenderLayer::Opaque, 0, 15, {{118,118,122,255}}, {{1,1,1,1,1,1}}},
    {kDirt, "dirt", true, true, RenderLayer::Opaque, 0, 15, {{121,83,54,255}}, {{2,2,2,2,2,2}}},
    {kGrass, "grass", true, true, RenderLayer::Opaque, 0, 15, {{92,150,65,255}}, {{3,2,4,4,4,4}}},
    {kGlass, "glass", true, false, RenderLayer::Translucent, 0, 1, {{165,211,224,150}}, {{5,5,5,5,5,5}}},
    {kGlowstone, "glowstone", true, true, RenderLayer::Opaque, 15, 15, {{235,187,82,255}}, {{6,6,6,6,6,6}}}
}};
const BlockDefinition kFallback{ kAir, "unknown", false, false, RenderLayer::Translucent, 0, 0,
    {{255,0,255,255}}, {{0,0,0,0,0,0}} };
}
const BlockDefinition& BlockRegistry::get(BlockId id) const noexcept {
    return id < kBlocks.size() ? kBlocks[id] : kFallback;
}
bool BlockRegistry::shouldRenderFace(BlockId own, BlockId neighbour) const noexcept {
    if (own == kAir) return false;
    if (neighbour == kAir) return true;
    if (own == neighbour) return false;
    return !get(neighbour).occludes;
}
const BlockRegistry& BlockRegistry::defaults() noexcept {
    static const BlockRegistry registry;
    return registry;
}
} // namespace voxelcraft
