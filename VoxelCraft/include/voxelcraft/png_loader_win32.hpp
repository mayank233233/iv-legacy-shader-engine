#pragma once
#include "voxelcraft/texture_atlas.hpp"
#include <filesystem>
#include <string>

namespace voxelcraft {
bool loadPngRgba(const std::filesystem::path& path, RgbaImage& image,
                 std::string* error = nullptr);
} // namespace voxelcraft
