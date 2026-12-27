#pragma once
#include "voxelcraft/player.hpp"
#include "voxelcraft/inventory.hpp"
#include "voxelcraft/survival.hpp"
#include <filesystem>
#include <string>
namespace voxelcraft {
class PlayerStore{
public:
 static bool save(const std::filesystem::path& path,const PlayerState& player,const Inventory& inventory,
                  const SurvivalState& survival,std::string* error=nullptr);
 static bool load(const std::filesystem::path& path,PlayerState& player,Inventory& inventory,
                  SurvivalState& survival,std::string* error=nullptr);
};
} // namespace voxelcraft
