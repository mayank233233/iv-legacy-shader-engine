#include "voxelcraft/chunk_store.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <exception>
#include <fstream>
#include <limits>
#include <system_error>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace voxelcraft {
namespace {
constexpr std::array<std::uint8_t,8> kMagic{{'V','X','C','H','U','N','K',0}};
constexpr std::uint32_t kVersion = 1;
constexpr std::size_t kSectionBytes = 8192U + 2048U + 2048U;
constexpr std::uint64_t kMaxChunkFileBytes = 2ULL * 1024ULL * 1024ULL;

void fail(std::string* error, const char* message) { if (error) *error = message; }
void appendU16(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v));
    out.push_back(static_cast<std::uint8_t>(v >> 8U));
}
void appendU32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(v >> (i * 8U)));
}
std::uint16_t readU16(const std::vector<std::uint8_t>& b, std::size_t p) {
    return static_cast<std::uint16_t>(b[p] | (static_cast<std::uint16_t>(b[p + 1]) << 8U));
}
std::uint32_t readU32(const std::vector<std::uint8_t>& b, std::size_t p) {
    return static_cast<std::uint32_t>(b[p]) |
        (static_cast<std::uint32_t>(b[p + 1]) << 8U) |
        (static_cast<std::uint32_t>(b[p + 2]) << 16U) |
        (static_cast<std::uint32_t>(b[p + 3]) << 24U);
}
std::int32_t readI32(const std::vector<std::uint8_t>& b, std::size_t p) {
    const std::uint32_t raw = readU32(b, p);
    std::int32_t value = 0;
    std::memcpy(&value, &raw, sizeof(value));
    return value;
}
std::uint32_t crc32(const std::uint8_t* data, std::size_t size) {
    std::uint32_t crc = 0xFFFFFFFFU;
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc & 1U) ? ((crc >> 1U) ^ 0xEDB88320U) : (crc >> 1U);
    }
    return ~crc;
}
}

std::filesystem::path ChunkStore::pathFor(const std::filesystem::path& directory,
                                          ChunkPos position) {
    return directory / (std::string("chunk_") + std::to_string(position.x) + "_" +
                         std::to_string(position.z) + ".vxc");
}

bool ChunkStore::exists(const std::filesystem::path& directory, ChunkPos position) noexcept {
    std::error_code ec;
    return std::filesystem::is_regular_file(pathFor(directory, position), ec) && !ec;
}

bool ChunkStore::save(const Chunk& chunk, const std::filesystem::path& path, std::string* error) {
    try {
        if (path.empty()) { fail(error, "Chunk save path is empty."); return false; }
        const std::uint16_t sections = chunk.sectionCount();
        const std::uint64_t estimate = 24ULL +
            static_cast<std::uint64_t>(sections) * kSectionBytes + 4ULL;
        if (sections == 0 || estimate > kMaxChunkFileBytes) {
            fail(error, "Chunk dimensions exceed the file safety limit."); return false;
        }
        std::vector<std::uint8_t> bytes;
        bytes.reserve(static_cast<std::size_t>(estimate));
        bytes.insert(bytes.end(), kMagic.begin(), kMagic.end());
        appendU32(bytes, kVersion);
        appendU32(bytes, static_cast<std::uint32_t>(chunk.position().x));
        appendU32(bytes, static_cast<std::uint32_t>(chunk.position().z));
        appendU16(bytes, sections);
        appendU16(bytes, chunk.hasPlayerEdits() ? 1U : 0U);
        for (std::size_t s = 0; s < sections; ++s) {
            const ChunkSection* section = chunk.section(s);
            for (BlockId id : section->blocks()) appendU16(bytes, id);
            const auto& sky = section->skyLights().bytes();
            const auto& block = section->blockLights().bytes();
            bytes.insert(bytes.end(), sky.begin(), sky.end());
            bytes.insert(bytes.end(), block.begin(), block.end());
        }
        appendU32(bytes, crc32(bytes.data(), bytes.size()));

        const auto parent = path.parent_path();
        if (!parent.empty()) {
            std::error_code ec;
            std::filesystem::create_directories(parent, ec);
            if (ec) { fail(error, "Could not create chunk directory."); return false; }
        }
        std::filesystem::path temp = path;
        temp += ".tmp";
        {
            std::ofstream output(temp, std::ios::binary | std::ios::trunc);
            if (!output) { fail(error, "Could not open temporary chunk file."); return false; }
            output.write(reinterpret_cast<const char*>(bytes.data()),
                         static_cast<std::streamsize>(bytes.size()));
            output.flush();
            if (!output) {
                output.close(); std::error_code ignored; std::filesystem::remove(temp, ignored);
                fail(error, "Writing chunk file failed."); return false;
            }
        }
#ifdef _WIN32
        if (!MoveFileExW(temp.c_str(), path.c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            std::error_code ignored; std::filesystem::remove(temp, ignored);
            fail(error, "Atomic chunk replacement failed."); return false;
        }
#else
        std::error_code ec;
        std::filesystem::rename(temp, path, ec);
        if (ec) {
            std::error_code ignored; std::filesystem::remove(temp, ignored);
            fail(error, "Atomic chunk replacement failed."); return false;
        }
#endif
        if (error) error->clear();
        return true;
    } catch (const std::exception&) {
        fail(error, "Unexpected error while saving chunk."); return false;
    }
}

bool ChunkStore::load(Chunk& chunk, const std::filesystem::path& path, std::string* error) {
    try {
        if (path.empty()) { fail(error, "Chunk load path is empty."); return false; }
        std::error_code ec;
        const std::uint64_t size = std::filesystem::file_size(path, ec);
        if (ec || size < 28 || size > kMaxChunkFileBytes) {
            fail(error, "Chunk file is missing, truncated or too large."); return false;
        }
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
        std::ifstream input(path, std::ios::binary);
        if (!input) { fail(error, "Could not open chunk file."); return false; }
        input.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!input || static_cast<std::size_t>(input.gcount()) != bytes.size()) {
            fail(error, "Could not read complete chunk file."); return false;
        }
        if (!std::equal(kMagic.begin(), kMagic.end(), bytes.begin())) {
            fail(error, "Chunk file signature mismatch."); return false;
        }
        const std::uint32_t version = readU32(bytes, 8);
        const ChunkPos position{readI32(bytes, 12), readI32(bytes, 16)};
        const std::uint16_t sections = readU16(bytes, 20);
        const std::uint16_t flags = readU16(bytes, 22);
        if (version != kVersion || !(position == chunk.position()) ||
            sections != chunk.sectionCount() || (flags & ~1U) != 0) {
            fail(error, "Chunk file metadata does not match the requested chunk."); return false;
        }
        const std::uint64_t expected = 24ULL +
            static_cast<std::uint64_t>(sections) * kSectionBytes + 4ULL;
        if (expected != size) { fail(error, "Chunk file length is inconsistent."); return false; }
        const std::uint32_t stored = readU32(bytes, bytes.size() - 4);
        if (stored != crc32(bytes.data(), bytes.size() - 4)) {
            fail(error, "Chunk checksum failed."); return false;
        }

        Chunk candidate(position, sections);
        std::size_t cursor = 24;
        for (std::size_t s = 0; s < sections; ++s) {
            std::array<BlockId, kSectionVolume> blocks{};
            for (BlockId& id : blocks) { id = readU16(bytes, cursor); cursor += 2; }
            std::array<std::uint8_t, kSectionVolume / 2> skyBytes{}, blockBytes{};
            std::copy_n(bytes.begin() + static_cast<std::ptrdiff_t>(cursor),
                        skyBytes.size(), skyBytes.begin());
            cursor += skyBytes.size();
            std::copy_n(bytes.begin() + static_cast<std::ptrdiff_t>(cursor),
                        blockBytes.size(), blockBytes.begin());
            cursor += blockBytes.size();
            NibbleArray sky, block;
            sky.setBytes(skyBytes); block.setBytes(blockBytes);
            ChunkSection* target = candidate.section(s);
            target->setBlocks(blocks);
            target->setLightArrays(sky, block);
        }
        candidate.restoreEditState((flags & 1U) != 0);
        chunk = std::move(candidate);
        if (error) error->clear();
        return true;
    } catch (const std::exception&) {
        fail(error, "Unexpected error while loading chunk."); return false;
    }
}

} // namespace voxelcraft
