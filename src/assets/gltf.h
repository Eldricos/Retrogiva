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
}
