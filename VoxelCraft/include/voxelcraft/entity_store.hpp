#pragma once
#include "voxelcraft/entities.hpp"
#include <filesystem>
#include <string>

namespace voxelcraft {
class EntityStore {
public:
    static bool save(const EntityManager& entities, const std::filesystem::path& path,
                     std::string* error = nullptr);
    static bool load(EntityManager& entities, const std::filesystem::path& path,
                     std::string* error = nullptr);
};
} // namespace voxelcraft
