#include "voxelcraft/greedy_mesher.hpp"
#include "voxelcraft/texture_atlas.hpp"
#include <algorithm>
#include <array>

namespace voxelcraft {
namespace {
struct FaceKey {
    BlockId block = kAir;
    std::uint16_t texture = 0;
    bool valid = false;
    bool operator==(const FaceKey& rhs) const noexcept {
        return valid == rhs.valid && (!valid || (block == rhs.block && texture == rhs.texture));
    }
};
int faceIndex(int axis, int direction) noexcept { return axis * 2 + (direction > 0 ? 1 : 0); }
void emitVertex(Mesh& mesh, const std::array<float,3>& p, const std::array<float,3>& n,
                const BlockDefinition& def, std::uint16_t texture, float u, float v) {
    mesh.vertices.push_back({p[0],p[1],p[2],n[0],n[1],n[2],
        def.color[0],def.color[1],def.color[2],def.color[3],texture,u,v});
}
}
Mesh GreedyMesher::build(const BlockSampler& sample, const BlockRegistry& registry,
                         const TextureUvSampler& uvSampler) {
    Mesh mesh;
    if (!sample) return mesh;
    std::array<FaceKey, 256> mask{};
    for (int axis = 0; axis < 3; ++axis) {
        const int u = (axis + 1) % 3;
        const int v = (axis + 2) % 3;
        for (int direction : {-1, 1}) {
            const std::array<float,3> normal = axis == 0 ? std::array<float,3>{{float(direction),0,0}} :
                axis == 1 ? std::array<float,3>{{0,float(direction),0}} :
                            std::array<float,3>{{0,0,float(direction)}};
            for (int plane = 0; plane <= 16; ++plane) {
                std::fill(mask.begin(), mask.end(), FaceKey{});
                for (int j = 0; j < 16; ++j) {
                    for (int i = 0; i < 16; ++i) {
                        std::array<int,3> own{{0,0,0}};
                        own[axis] = direction > 0 ? plane - 1 : plane;
                        own[u] = i; own[v] = j;
                        std::array<int,3> neighbour = own;
                        neighbour[axis] += direction;
                        const BlockId id = sample(own[0],own[1],own[2]);
                        const BlockId other = sample(neighbour[0],neighbour[1],neighbour[2]);
                        if (registry.shouldRenderFace(id, other)) {
                            const int index = faceIndex(axis,direction);
                            mask[static_cast<std::size_t>(j * 16 + i)] =
                                FaceKey{id,registry.get(id).faceTextures[static_cast<std::size_t>(index)],true};
                        }
                    }
                }
                for (int j = 0; j < 16; ++j) {
                    for (int i = 0; i < 16;) {
                        const std::size_t start = static_cast<std::size_t>(j * 16 + i);
                        const FaceKey key = mask[start];
                        if (!key.valid) { ++i; continue; }
                        int width = 1;
                        while (i + width < 16 && mask[start + static_cast<std::size_t>(width)] == key) ++width;
                        int height = 1;
                        bool extend = true;
                        while (j + height < 16 && extend) {
                            for (int k = 0; k < width; ++k) {
                                if (!(mask[static_cast<std::size_t>((j + height) * 16 + i + k)] == key)) {
                                    extend = false; break;
                                }
                            }
                            if (extend) ++height;
                        }
                        for (int yy = 0; yy < height; ++yy)
                            for (int xx = 0; xx < width; ++xx)
                                mask[static_cast<std::size_t>((j + yy) * 16 + i + xx)] = FaceKey{};
                        const float planeF = static_cast<float>(plane);
                        const float i0 = static_cast<float>(i), i1 = static_cast<float>(i + width);
                        const float j0 = static_cast<float>(j), j1 = static_cast<float>(j + height);
                        std::array<float,3> p0{{0,0,0}}, p1{{0,0,0}}, p2{{0,0,0}}, p3{{0,0,0}};
                        p0[axis]=planeF; p1[axis]=planeF; p2[axis]=planeF; p3[axis]=planeF;
                        p0[u]=i0; p1[u]=i1; p2[u]=i1; p3[u]=i0;
                        p0[v]=j0; p1[v]=j0; p2[v]=j1; p3[v]=j1;
                        const auto& def = registry.get(key.block);
                        const TextureUv uv = uvSampler ? uvSampler(key.texture) : TextureUv{};
                        // The atlas stores a 16x16 repetition of each block tile. Scale
                        // UVs by the merged rectangle dimensions so greedy faces tile,
                        // rather than stretching a single source texel image across a face.
                        const float du = (uv.u1 - uv.u0) / 16.0f;
                        const float dv = (uv.v1 - uv.v0) / 16.0f;
                        const float u1 = uv.u0 + du * static_cast<float>(width);
                        const float v1 = uv.v0 + dv * static_cast<float>(height);
                        if (direction > 0) {
                            emitVertex(mesh,p0,normal,def,key.texture,uv.u0,uv.v0);
                            emitVertex(mesh,p1,normal,def,key.texture,u1,uv.v0);
                            emitVertex(mesh,p2,normal,def,key.texture,u1,v1);
                            emitVertex(mesh,p3,normal,def,key.texture,uv.u0,v1);
                        } else {
                            emitVertex(mesh,p0,normal,def,key.texture,uv.u0,uv.v0);
                            emitVertex(mesh,p3,normal,def,key.texture,uv.u0,v1);
                            emitVertex(mesh,p2,normal,def,key.texture,u1,v1);
                            emitVertex(mesh,p1,normal,def,key.texture,u1,uv.v0);
                        }
                        ++mesh.quadCount;
                        i += width;
                    }
                }
            }
        }
    }
    return mesh;
}
std::size_t GreedyMesher::countVisibleUnitFaces(const BlockSampler& sample, const BlockRegistry& registry) {
    if (!sample) return 0;
    std::size_t count = 0;
    for (int axis = 0; axis < 3; ++axis) {
        const int u=(axis+1)%3, v=(axis+2)%3;
        for (int direction : {-1,1}) for (int plane=0; plane<=16; ++plane)
            for (int j=0;j<16;++j) for (int i=0;i<16;++i) {
                std::array<int,3> own{{0,0,0}};
                own[axis] = direction>0 ? plane-1 : plane;
                own[u]=i; own[v]=j;
                auto neighbour=own; neighbour[axis]+=direction;
                if (registry.shouldRenderFace(sample(own[0],own[1],own[2]),
                                              sample(neighbour[0],neighbour[1],neighbour[2]))) ++count;
            }
    }
    return count;
}
} // namespace voxelcraft
