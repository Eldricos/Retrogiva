// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include "graphics/gfx3d.h"
#include "graphics/material.h"
#include "image/image.h"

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
    bool hasUv2=false;
};
struct StaticMesh {
    std::string name;
    std::vector<StaticPrimitive> primitives;
};
struct StaticGeometry { std::vector<StaticMesh> meshes; };
// Embedded GLB, mesh-local coordinates. Failure clears output.
// No external IO, scene traversal, texture decoding or GPU calls.
bool importStaticGlb(std::span<const uint8_t> bytes,StaticGeometry &out,std::string &error);
enum class ObjectKind { render,room,portal,collision,player_spawn,enemy_spawn,door,keycard_reader,trigger,pickup,navigation,audio_emitter,point_light,elevator,particle_emitter };
enum class TriggerMode { enter, exit, hold, once };
enum class TriggerAction { open, close, toggle };
enum class LightMotion { steady,flicker,pulse };
struct LightProperties {
    reluva::gfx::Vec3 color{1,1,1};
    float radius=4,intensity=1,low=.4f,frequency=2;
    LightMotion motion=LightMotion::steady;
};
struct ObjectMetadata {
    int version=0; // 0 = untagged
    ObjectKind kind=ObjectKind::render;
    std::string id,room,roomTo,target,resource,key;
    int roomNode=-1,roomToNode=-1,targetNode=-1;
    bool visible=true;
    LightProperties light;
    TriggerMode triggerMode=TriggerMode::enter;
    TriggerAction triggerAction=TriggerAction::open;
};
// Parse a node extras JSON value; unrelated custom properties are ignored.
bool parseObjectMetadata(std::string_view json,ObjectMetadata &out,std::string &error);
struct SceneNode {
    std::string name;
    ObjectMetadata metadata;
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
    std::vector<size_t> roots,instances,objects,renderInstances;
    bool hasBounds=false;
    reluva::gfx::Vec3 minimum{},maximum{};
};
// Resolve typed references within active scene; also builds renderInstances.
bool resolveObjectMetadata(StaticScene &scene,std::string &error);
// -1 selects declared default, first scene, or implicit parentless roots.
// Mesh geometry stays shared and local; bounds are conservative world AABBs.
bool importStaticScene(std::span<const uint8_t> bytes,StaticScene &out,std::string &error,int sceneIndex=-1);

struct ImportedTexture {
    int image=-1; // index in MaterialAssets::images
    reluva::gfx::TextureParams sampler;
};
struct ImportedMaterial {
    material::Material value; // texture IDs remain zero until binding
    int baseTexture=-1,emissiveTexture=-1,lightmapTexture=-1;
    bool gltfUnlit=false;
};
struct MaterialAssets {
    std::vector<reluva::image::Image> images;
    std::vector<ImportedTexture> textures;
    std::vector<ImportedMaterial> materials;
    ImportedMaterial fallback;
    std::vector<std::string> warnings;
};
// Embedded core PNG/JPEG images only. Does not upload GPU resources.
// Failure clears output. Texture slots retain source indices.
bool importGlbMaterials(std::span<const uint8_t> bytes,MaterialAssets &out,std::string &error);
// Bind source texture slots to uploaded renderer IDs; -1 selects fallback.
bool bindMaterial(const MaterialAssets &assets,int index,std::span<const reluva::gfx::TextureId> ids,
                  material::Material &out);
struct StaticAsset {
    StaticScene scene;
    MaterialAssets surfaces;
};
bool importStaticAsset(std::span<const uint8_t> bytes,StaticAsset &out,std::string &error,int sceneIndex=-1);
}
