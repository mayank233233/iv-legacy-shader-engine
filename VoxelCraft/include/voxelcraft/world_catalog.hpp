#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
namespace voxelcraft {
struct WorldInfo { std::string name; std::uint32_t seed=0; };
class WorldCatalog {
public:
 static bool isValidName(const std::string&);
 static bool list(const std::filesystem::path&,std::vector<WorldInfo>&,std::string* error=nullptr);
 static bool create(const std::filesystem::path&,const std::string&,std::uint32_t,std::string* error=nullptr);
 static bool remove(const std::filesystem::path&,const std::string&,std::string* error=nullptr);
};
}