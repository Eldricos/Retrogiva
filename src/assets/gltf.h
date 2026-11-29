// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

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
}
