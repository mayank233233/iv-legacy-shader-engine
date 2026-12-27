#pragma once
#include <array>
#include <cstdint>

namespace voxelcraft {
using BlockId = std::uint16_t;

constexpr BlockId kAir = 0;
constexpr BlockId kStone = 1;
constexpr BlockId kDirt = 2;
constexpr BlockId kGrass = 3;
constexpr BlockId kGlass = 4;
constexpr BlockId kGlowstone = 5;

enum class RenderLayer : std::uint8_t { Opaque, Cutout, Translucent };

struct BlockDefinition {
    BlockId id;
    const char* name;
    bool solid;
    bool occludes;
    RenderLayer layer;
    std::uint8_t lightEmission;
    std::uint8_t lightOpacity;
    std::array<std::uint8_t, 4> color;
    std::array<std::uint16_t, 6> faceTextures;
};

class BlockRegistry {
public:
    const BlockDefinition& get(BlockId id) const noexcept;
    bool shouldRenderFace(BlockId own, BlockId neighbour) const noexcept;
    static const BlockRegistry& defaults() noexcept;
private:
    BlockRegistry() = default;
};
} // namespace voxelcraft
