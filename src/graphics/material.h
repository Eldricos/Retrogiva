// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "graphics/gfx3d.h"
#include "graphics/atmosphere.h"
#include <string>
#include <vector>
namespace retrogiva::material {
using namespace reluva::gfx;
enum class Lighting { unlit, vertexColor, directional, local };
enum class SurfaceMode { opaque, cutout, translucent, additive };
struct Material {
    std::string name;
    TextureId base=0,lightmap=0,environment=0,emissive=0;
    Lighting lighting=Lighting::vertexColor;
    SurfaceMode surface=SurfaceMode::opaque;
    std::array<float,4> tint{1,1,1,1};
    Vec3 ambient{0.35f,0.35f,0.35f},directed{0.65f,0.65f,0.65f},direction{0,1,0};
    float cutoff=0.5f,reflection=0.25f,emission=1;
    bool doubleSided=false;
    bool vertexAlpha=false,unlitVertexColor=false;
    Vec3 emissionTint{1,1,1};
    std::vector<atmosphere::Light> lights;
    bool additiveLocalLights=false;
    bool animatedEmission=false;
    atmosphere::Flicker flicker;
    std::array<float,2> uvScale{1,1},uvOffset{0,0},uvScroll{0,0};
    float uvRotation=0,uvSpin=0; // radians and radians per second
};
using Fog=atmosphere::Fog;
struct Instance {
    MeshId mesh=0;
    uint32_t firstIndex=0,indexCount=0;
    Mat4 model=identity();
    Vec3 center{}; // world-space sorting center
    bool mirrored=false;
};
bool valid(const Material &m);
bool transparent(SurfaceMode mode);
std::vector<DrawCall> passes(const Material &m,const Instance &instance,float seconds,const Fog &fog={});
// Stable material identifiers, zero reserved for invalid; names unique.
using Id=uint32_t;
class Library {
public:
    Id add(Material material);
    const Material *find(Id id) const;
    Id find(const std::string &name) const;
private:
    std::vector<Material> materials_;
};
class Queue {
public:
    bool add(const Material &m,const Instance &instance,float seconds,const Fog &fog={});
    // Append a previously validated invariant group, updating only frame time.
    // Caller must ensure the template matches material, transform and fog.
    bool addPrepared(SurfaceMode surface,const Vec3& center,const std::vector<DrawCall>& prepared,float seconds);
    std::vector<DrawCall> ordered(const Vec3 &eye,const Vec3 &forward) const;
    // Optional capacity hints; clear retains both buffers for reuse.
    void reserve(size_t groups,size_t passes){items_.reserve(groups);draws_.reserve(passes);}
    void clear(){items_.clear();draws_.clear();}
private:
    struct Item {bool transparent;Vec3 center;size_t first,count;};
    std::vector<Item> items_;
    std::vector<DrawCall> draws_;
};
}
