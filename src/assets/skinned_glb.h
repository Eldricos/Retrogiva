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
enum class ChannelPath { translation, rotation, scale };
enum class Interpolation { step, linear, cubicSpline };
enum class Playback { clamp, loop };
struct AnimationChannel {
    size_t node=0;
    ChannelPath path=ChannelPath::translation;
    Interpolation interpolation=Interpolation::linear;
    std::vector<float> times;
    // CUBICSPLINE stores in-tangent, value, out-tangent per key.
    std::vector<std::array<float,4>> values;
};
struct AnimationClip {
    std::string name;
    float duration=0; // seconds from glTF time zero
    std::vector<AnimationChannel> channels;
};
struct LocalPose {
    std::array<float,3> translation{0,0,0},scale{1,1,1};
    std::array<float,4> rotation{0,0,0,1};
    reluva::gfx::Mat4 matrix{};
    bool matrixAuthored=false;
};
struct EvaluatedPose {
    std::vector<reluva::gfx::Mat4> local,world;
};
struct JointPalette {
    size_t meshNode=0,skin=0;
    // glTF joint order; mesh-local deformation matrices.
    std::vector<reluva::gfx::Mat4> matrices;
};
struct SkinnedAsset {
    StaticGeometry geometry;
    std::vector<SkeletonNode> nodes;
    std::vector<size_t> parentFirst;
    std::vector<Skin> skins;
    std::vector<AnimationClip> clips;
    // Indexed by mesh, primitive, vertex. Empty for unskinned primitives.
    std::vector<std::vector<std::vector<Influence>>> influences;
};
// Embedded GLB only; transactional failure clears output. All source nodes
// retained (including non-joint ancestors). No pose evaluation or GPU calls.
bool importSkinnedGlb(std::span<const uint8_t>,SkinnedAsset&,std::string&);
// Samples imported clips into local poses, starting from authored defaults.
// Invalid input clears output. No world transforms or deformation yet.
bool sampleClip(const SkinnedAsset&,size_t clip,double seconds,Playback,
                std::vector<LocalPose>&,std::string&);
// Authored defaults, not necessarily the original bind pose.
void defaultLocalPose(const SkinnedAsset&,std::vector<LocalPose>&);
// Column-major T*R*S, parent world * local. Clears output on failure.
bool evaluatePose(const SkinnedAsset&,std::span<const LocalPose>,EvaluatedPose&,std::string&);
// Per instance: inverse(meshWorld) * jointWorld * inverseBind.
// Use the evaluated mesh world matrix for the subsequent model transform.
bool buildJointPalette(const SkinnedAsset&,const EvaluatedPose&,size_t meshNode,
                       JointPalette&,std::string&);
// Shared internal geometry decoder; not a public static-scene entry point.
bool importGeometry(std::span<const uint8_t>,StaticGeometry&,std::string&,bool allowSkin);
}
