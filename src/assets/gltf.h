// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>
#include "graphics/gfx3d.h"

namespace retrogiva::assets {
enum class GltfFormat { unknown, json, binary };
struct GltfInfo {
    GltfFormat format=GltfFormat::unknown;
    size_t scenes=0,nodes=0,meshes=0,materials=0,accessors=0,buffers=0;
    size_t images=0,animations=0,skins=0;
};
// M3.1 metadata probe only. Does not resolve URIs or read accessor bytes.
// Intended for trusted authored assets, not hostile file validation.
bool inspectGltf(std::span<const uint8_t> bytes,GltfInfo &out,std::string &error);
struct StaticPrimitive {
    std::vector<reluva::gfx::Vertex> vertices;
    std::vector<uint32_t> indices;
    reluva::gfx::Vec3 minimum{},maximum{};
    int material=-1; // source material index, not yet converted
};
struct StaticMesh {
    std::string name;
    std::vector<StaticPrimitive> primitives;
};
struct StaticGeometry { std::vector<StaticMesh> meshes; };
// Embedded GLB, mesh-local coordinates. Failure clears output.
// No external IO, scene traversal, texture decoding or GPU calls.
bool importStaticGlb(std::span<const uint8_t> bytes,StaticGeometry &out,std::string &error);
struct SceneNode {
    std::string name;
    int parent=-1,mesh=-1;
    std::vector<size_t> children;
    reluva::gfx::Mat4 local{},world{},normalMatrix{};
    bool mirrored=false,active=false,hasBounds=false;
    reluva::gfx::Vec3 minimum{},maximum{};
    reluva::gfx::Cull culling(bool doubleSided=false) const {
        return doubleSided?reluva::gfx::Cull::kNone:mirrored?reluva::gfx::Cull::kFront:reluva::gfx::Cull::kBack;
    }
};
struct StaticScene {
    StaticGeometry geometry;
    std::string name;
    int sceneIndex=-1;
    std::vector<SceneNode> nodes;
    std::vector<size_t> roots,instances;
    bool hasBounds=false;
    reluva::gfx::Vec3 minimum{},maximum{};
};
// -1 selects declared default, first scene, or implicit parentless roots.
// Mesh geometry stays shared and local; bounds are conservative world AABBs.
bool importStaticScene(std::span<const uint8_t> bytes,StaticScene &out,std::string &error,int sceneIndex=-1);
}
