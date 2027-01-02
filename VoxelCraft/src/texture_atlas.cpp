#include "voxelcraft/texture_atlas.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace voxelcraft {
namespace {
void fail(std::string* error, const char* message) { if (error) *error = message; }
std::uint32_t nextPowerOfTwo(std::uint32_t value) noexcept {
    if (value <= 1) return 1;
    --value;
    for (std::uint32_t shift = 1; shift < 32; shift <<= 1U) value |= value >> shift;
    return value + 1;
}
}

RgbaImage makeBuiltinBlockTexture(std::uint16_t textureId) {
    RgbaImage image;
    image.width = image.height = 16;
    image.pixels.resize(16U * 16U * 4U);
    std::array<int,3> base{{128,128,128}};
    switch (textureId) {
    case 1: base={{118,118,122}}; break;    // stone
    case 2: base={{121,83,54}}; break;      // dirt
    case 3: base={{92,150,65}}; break;      // grass top
    case 4: base={{121,83,54}}; break;      // grass side
    case 5: base={{165,211,224}}; break;    // glass
    case 6: base={{235,187,82}}; break;     // glowstone
    case 7: base={{125,91,55}}; break;       // oak bark
    case 8: base={{166,128,79}}; break;      // oak end grain
    case 9: base={{67,125,52}}; break;       // oak leaves
    case 10: base={{174,133,81}}; break;     // oak planks
    case 11: base={{218,202,145}}; break;    // sand
    case 12: base={{62,119,190}}; break;     // water
    case 13: base={{103,103,105}}; break;    // coal ore
    case 14: base={{133,130,124}}; break;    // gravel
    case 15: base={{235,241,247}}; break;    // snow
    case 16: base={{157,207,235}}; break;    // ice
    case 17: base={{91,66,43}}; break;       // spruce bark
    case 18: base={{139,105,68}}; break;     // spruce end grain
    case 19: base={{48,91,65}}; break;       // spruce leaves
    case 20: base={{133,112,100}}; break;    // iron ore
    case 21: base={{145,105,83}}; break;     // copper ore
    case 22: base={{72,143,64}}; break;       // cactus side
    default: base={{150,0,150}}; break;
    }
    const auto hash=[](std::uint32_t x,std::uint32_t y,std::uint32_t id) {
        std::uint32_t h=id*0x9E3779B9U+x*0x85EBCA6BU+y*0xC2B2AE35U;
        h^=h>>16U;h*=0x7FEB352DU;h^=h>>15U;h*=0x846CA68BU;h^=h>>16U;
        return h;
    };
    for (std::uint32_t y=0;y<16;++y) for (std::uint32_t x=0;x<16;++x) {
        const std::uint32_t h=hash(x,y,textureId);
        int variation=static_cast<int>((h>>27U)&15U)-7;
        bool dark=false,bright=false;
        switch(textureId) {
        case 1: dark=(h%5U)==0U;bright=(h%17U)==0U;break;
        case 2: dark=(h%6U)==0U;bright=(h%19U)==0U;break;
        case 3: dark=(h%8U)==0U;bright=(h%13U)==0U;break;
        case 4: dark=(y<3U)||(h%8U)==0U;bright=(h%17U)==0U;break;
        case 5: dark=((x+y)%7U)==0U;bright=((x+2U*y)%9U)==0U;break;
        case 6: dark=(h%9U)==0U;bright=(h%3U)==0U;break;
        case 7: dark=(x%4U==0U)||((h&31U)==0U); break;
        case 8: { const int dx=static_cast<int>(x)-7,dy=static_cast<int>(y)-7;
                  const int ring=(dx*dx+dy*dy)/5; dark=(ring%2)==0; break; }
        case 9: case 19: dark=(h%7U)==0U;bright=(h%11U)==0U;break;
        case 10: dark=(y%4U==0U)||((x%8U==0U)&&(y%4U==1U));break;
        case 11: dark=(h%19U)==0U;bright=(h%23U)==0U;break;
        case 12: dark=((y+(x/5U))%5U)==0U;bright=((y+(x/5U))%7U)==0U;break;
        case 13: case 20: case 21: dark=(h%13U)<3U;bright=(h%29U)==0U;break;
        case 22: dark=(x%5U==0U)||((h&31U)==0U);bright=(x%7U==0U&&(y%3U==1U));break;
        case 14: dark=(h%5U)==0U;bright=(h%7U)==0U;break;
        case 15: dark=(h%31U)==0U;break;
        case 16: dark=((x+y)%11U)==0U||((x+2U*y)%17U)==0U;bright=(h%13U)==0U;break;
        case 17: dark=(x%3U==0U)||((h&15U)==0U);break;
        case 18: { const int dx=static_cast<int>(x)-7,dy=static_cast<int>(y)-7;
                   dark=(((dx*dx+dy*dy)/4)%2)==0;break; }
        default: break;
        }
        int shade=variation+(dark?-27:0)+(bright?18:0);
        if(textureId==8||textureId==18) shade=variation+(dark?-19:7);
        if(textureId==12) shade=variation+(dark?-12:0);
        if(textureId==5) shade=variation+(dark?-12:10);
        const std::size_t offset=(static_cast<std::size_t>(y)*16U+x)*4U;
        for(std::size_t c=0;c<3;++c)
            image.pixels[offset+c]=static_cast<std::uint8_t>(std::max(0,std::min(255,base[c]+shade)));
        image.pixels[offset+3]=textureId==5?static_cast<std::uint8_t>(150U+((h>>24U)&63U)):255;
    }
    return image;
}

void TextureAtlas::clear() noexcept {
    width_ = height_ = 0;
    pixels_.clear();
    uv_.clear();
}

bool TextureAtlas::build(const std::map<std::uint16_t, RgbaImage>& images,
                         std::uint32_t maxDimension, std::uint32_t padding,
                         std::string* error) {
    clear();
    if (images.empty() || maxDimension < 16 || maxDimension > 4096 || padding > 8) {
        fail(error, "Invalid atlas inputs or limits."); return false;
    }
    const RgbaImage& first = images.begin()->second;
    if (!first.valid() || first.width != first.height || first.width > 1024) {
        fail(error, "Atlas images must be valid square RGBA images."); return false;
    }
    const std::uint32_t tile = first.width;
    for (const auto& entry : images) {
        if (!entry.second.valid() || entry.second.width != tile || entry.second.height != tile) {
            fail(error, "All atlas tiles must use the same square dimensions."); return false;
        }
    }

    constexpr std::uint32_t kRepeat = 16;
    const std::uint64_t patch64 = static_cast<std::uint64_t>(tile) * kRepeat;
    const std::uint64_t pitch64 = patch64 + 2ULL * padding;
    const std::uint32_t patch = static_cast<std::uint32_t>(patch64);
    const std::uint32_t pitch = static_cast<std::uint32_t>(pitch64);
    const std::uint32_t columns = static_cast<std::uint32_t>(
        std::ceil(std::sqrt(static_cast<double>(images.size()))));
    const std::uint32_t rows = static_cast<std::uint32_t>(
        (images.size() + columns - 1U) / columns);
    const std::uint64_t requiredW = static_cast<std::uint64_t>(columns) * pitch;
    const std::uint64_t requiredH = static_cast<std::uint64_t>(rows) * pitch;
    if (requiredW > maxDimension || requiredH > maxDimension) {
        fail(error, "Texture atlas exceeds the configured maximum size."); return false;
    }
    const std::uint32_t dimension = nextPowerOfTwo(static_cast<std::uint32_t>(
        std::max(requiredW, requiredH)));
    if (dimension > maxDimension) {
        fail(error, "Power-of-two atlas exceeds the configured maximum size."); return false;
    }
    const std::uint64_t byteCount = static_cast<std::uint64_t>(dimension) * dimension * 4ULL;
    if (byteCount > 64ULL * 1024ULL * 1024ULL ||
        byteCount > std::numeric_limits<std::size_t>::max()) {
        fail(error, "Texture atlas allocation exceeds the safety limit."); return false;
    }

    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(byteCount), 0);
    std::map<std::uint16_t, TextureUv> uv;
    std::size_t index = 0;
    for (const auto& entry : images) {
        const std::uint32_t column = static_cast<std::uint32_t>(index % columns);
        const std::uint32_t row = static_cast<std::uint32_t>(index / columns);
        const std::uint32_t originX = column * pitch + padding;
        const std::uint32_t originY = row * pitch + padding;

        // Duplicate border texels into padding to reduce atlas edge bleeding.
        for (std::int64_t y = -static_cast<std::int64_t>(padding);
             y < static_cast<std::int64_t>(patch + padding); ++y) {
            for (std::int64_t x = -static_cast<std::int64_t>(padding);
                 x < static_cast<std::int64_t>(patch + padding); ++x) {
                const std::int64_t cx = std::max<std::int64_t>(0, std::min<std::int64_t>(patch - 1, x));
                const std::int64_t cy = std::max<std::int64_t>(0, std::min<std::int64_t>(patch - 1, y));
                const std::uint32_t sx = static_cast<std::uint32_t>(cx % tile);
                const std::uint32_t sy = static_cast<std::uint32_t>(cy % tile);
                const std::uint32_t dx = static_cast<std::uint32_t>(
                    static_cast<std::int64_t>(originX) + x);
                const std::uint32_t dy = static_cast<std::uint32_t>(
                    static_cast<std::int64_t>(originY) + y);
                const std::size_t src = (static_cast<std::size_t>(sy) * tile + sx) * 4U;
                const std::size_t dst = (static_cast<std::size_t>(dy) * dimension + dx) * 4U;
                std::copy_n(entry.second.pixels.begin() + static_cast<std::ptrdiff_t>(src),
                            4, pixels.begin() + static_cast<std::ptrdiff_t>(dst));
            }
        }
        const float inv = 1.0f / static_cast<float>(dimension);
        TextureUv rect;
        rect.u0 = static_cast<float>(originX) * inv;
        rect.v0 = static_cast<float>(originY) * inv;
        rect.u1 = static_cast<float>(originX + patch) * inv;
        rect.v1 = static_cast<float>(originY + patch) * inv;
        uv.emplace(entry.first, rect);
        ++index;
    }
    width_ = height_ = dimension;
    pixels_.swap(pixels);
    uv_.swap(uv);
    if (error) error->clear();
    return true;
}

TextureUv TextureAtlas::uvRect(std::uint16_t textureId) const noexcept {
    const auto found = uv_.find(textureId);
    return found == uv_.end() ? TextureUv{} : found->second;
}

} // namespace voxelcraft
