#include "voxelcraft/world_catalog.hpp"
#include <filesystem>
#include <iostream>
#include <vector>

int main() {
    using namespace voxelcraft;
    const auto path = std::filesystem::temp_directory_path() / "vx_world_catalog_test";
    std::error_code ec;
    std::filesystem::remove_all(path, ec);

    int failures = 0;
    const auto check = [&](bool value, const char* label) {
        if (!value) {
            std::cerr << "FAIL " << label << "\n";
            ++failures;
        }
    };

    std::string error;
    std::vector<WorldInfo> worlds;
    check(WorldCatalog::isValidName("World_01"), "valid name");
    check(!WorldCatalog::isValidName("../bad"), "traversal");
    check(!WorldCatalog::isValidName("bad name"), "space");
    check(WorldCatalog::create(path, "World_01", 0x12345678, &error), "create");
    check(!WorldCatalog::create(path, "World_01", 1, &error), "duplicate");
    check(WorldCatalog::list(path, worlds, &error), "list");
    check(worlds.size() == 1 && worlds[0].seed == 0x12345678, "seed");
    check(!WorldCatalog::remove(path, "../bad", &error), "safe delete");
    check(WorldCatalog::remove(path, "World_01", &error), "delete");
    check(WorldCatalog::list(path, worlds, &error) && worlds.empty(), "empty list");

    std::filesystem::remove_all(path, ec);
    return failures ? 1 : 0;
}
