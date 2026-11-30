// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "assets/gltf.h"
#include <array>
namespace retrogiva::assets {
struct SkeletonNode {
    std::string name;
    int parent=-1,mesh=-1,skin=-1;
    reluva::gfx::Mat4 local{};
    std::array<float,3> translation{0,0,0},scale{1,1,1};
    std::array<float,4> rotation{0,0,0,1}; // XYZW
    bool matrixAuthored=false;
};
struct Skin {
    std::string name;
    int skeletonRoot=-1;
    std::vector<size_t> joints; // glTF palette order, indexes into nodes
    std::vector<reluva::gfx::Mat4> inverseBind;
};
struct Influence {
    std::array<uint16_t,4> joints{};
    std::array<float,4> weights{};
};
struct SkinnedAsset {
    StaticGeometry geometry;
    std::vector<SkeletonNode> nodes;
    std::vector<size_t> parentFirst;
    std::vector<Skin> skins;
    // Indexed by mesh, primitive, vertex. Empty for unskinned primitives.
    std::vector<std::vector<std::vector<Influence>>> influences;
};
// Embedded GLB only; transactional failure clears output. All source nodes
// retained (including non-joint ancestors). No pose evaluation or GPU calls.
bool importSkinnedGlb(std::span<const uint8_t>,SkinnedAsset&,std::string&);
// Shared internal geometry decoder; not a public static-scene entry point.
bool importGeometry(std::span<const uint8_t>,StaticGeometry&,std::string&,bool allowSkin);
}
