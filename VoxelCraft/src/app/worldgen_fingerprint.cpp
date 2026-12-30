#include "voxelcraft/terrain_generator.hpp"
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <limits>

namespace {
bool parseInt(const char* text, std::int32_t& out) {
    if (!text || !*text) return false;
    errno = 0;
    char* end = nullptr;
    const long long value = std::strtoll(text, &end, 10);
    if (errno || end == text || *end != '\0' ||
        value < std::numeric_limits<std::int32_t>::min() ||
        value > std::numeric_limits<std::int32_t>::max()) return false;
    out = static_cast<std::int32_t>(value);
    return true;
}
bool parseSeed(const char* text, std::uint32_t& out) {
    if (!text || !*text) return false;
    errno = 0;
    char* end = nullptr;
    const unsigned long long value = std::strtoull(text, &end, 0);
    if (errno || end == text || *end != '\0' ||
        value > std::numeric_limits<std::uint32_t>::max()) return false;
    out = static_cast<std::uint32_t>(value);
    return true;
}
void hashByte(std::uint64_t& hash, std::uint8_t value) {
    hash ^= value;
    hash *= UINT64_C(1099511628211);
}
void hashU32(std::uint64_t& hash, std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8)
        hashByte(hash, static_cast<std::uint8_t>(value >> shift));
}
}
int main(int argc, char** argv) {
    if (argc == 2 && (std::string(argv[1]) == "--help" ||
                      std::string(argv[1]) == "-h")) {
        std::cout << "Usage: voxelcraft_worldgen_fingerprint [seed [chunk_x [chunk_z]]]\n"
                     "Defaults: seed=0x00C0FFEE, chunk_x=0, chunk_z=0\n"
                     "Prints a deterministic FNV-1a-64 fingerprint of one generated 16x64x16 chunk.\n";
        return 0;
    }
    if (argc > 4) {
        std::cerr << "Too many arguments. Use --help.\n";
        return 2;
    }
    std::uint32_t seed = UINT32_C(0x00C0FFEE);
    std::int32_t cx = 0, cz = 0;
    if ((argc > 1 && !parseSeed(argv[1], seed)) ||
        (argc > 2 && !parseInt(argv[2], cx)) ||
        (argc > 3 && !parseInt(argv[3], cz))) {
        std::cerr << "Invalid seed or chunk coordinate. Use --help.\n";
        return 2;
    }
    voxelcraft::Chunk chunk({cx, cz}, 4);
    voxelcraft::TerrainGenerator::populate(chunk, seed);
    std::uint64_t hash = UINT64_C(14695981039346656037);
    hashU32(hash, seed);
    hashU32(hash, static_cast<std::uint32_t>(cx));
    hashU32(hash, static_cast<std::uint32_t>(cz));
    for (int y = 0; y < chunk.height(); ++y)
        for (int z = 0; z < 16; ++z)
            for (int x = 0; x < 16; ++x) {
                const auto id = chunk.getLocal(x, y, z);
                hashByte(hash, static_cast<std::uint8_t>(id & 0xffU));
                hashByte(hash, static_cast<std::uint8_t>(id >> 8U));
            }
    std::cout << "format=voxelcraft-worldgen-fnv1a64-v1\n"
              << "generator=voxelcraft-prototype\n"
              << "seed=" << seed << "\n"
              << "chunk_x=" << cx << "\n"
              << "chunk_z=" << cz << "\n"
              << "dimensions=16x64x16\n"
              << "hash=" << std::hex << std::setfill('0') << std::setw(16) << hash
              << std::dec << "\n";
    return 0;
}
