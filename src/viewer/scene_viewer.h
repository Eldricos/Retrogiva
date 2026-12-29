// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "world/visibility.h"
#include "world/scene_lights.h"
#include <filesystem>
#include "viewer/benchmark.h"
namespace retrogiva::viewer {
using namespace reluva::gfx;
bool load(const std::filesystem::path &path,assets::StaticAsset &asset,std::string &error);
struct Camera {
    Vec3 eye{},home{};
    float yaw=0,pitch=0,homeYaw=0,homePitch=0,speed=3,farPlane=100;
    Vec3 forward() const;
    void reset();
    void turn(float x,float y);
    void move(float f,float s,float vertical,float seconds);
    Mat4 viewProjection(float aspect) const;
};
Camera cameraFor(const assets::StaticScene &scene);
// Shared viewer and native diagnostic selection; empty mask means unrestricted.
struct NodeVisibility {world::Visibility rooms;std::vector<uint8_t> mask;size_t nodes=0;};
// Scene/world geometry must remain unchanged while this cache is used.
// Portal open states and camera changes do not invalidate containment.
class StaticContainment {
public:
    StaticContainment(const assets::StaticScene&,const world::IndoorWorld&);
    bool matches(const assets::StaticScene&,const world::IndoorWorld&)const;
    bool contains(size_t node)const{return node<contained_.size()&&contained_[node]!=0;}
private:
    const assets::StaticScene* scene_;
    const world::IndoorWorld* world_;
    std::vector<uint8_t> contained_;
};
NodeVisibility selectNodes(const assets::StaticScene&,const world::IndoorWorld&,world::RoomId,const Camera&,float aspect,bool optimize,bool movingMechanisms=false,const StaticContainment* cache=nullptr);
float indicatorFactor(std::string_view id,std::span<const world::SceneLight> lights,float seconds);
// Optional CPU timing for static scene draw-list construction; reset per call.
struct SceneDrawTiming {double lightingMs=0,materialMs=0,orderingMs=0;material::ScheduleStats schedule{};};
struct ScheduleView {Mat4 viewProj;int width=0,height=0;};
// Owns GPU handles; renderer must outlive this object.
class Resources {
public:
    explicit Resources(Renderer3D &renderer):r_(renderer){}
    ~Resources(){clear();}
    Resources(const Resources&)=delete;
    Resources& operator=(const Resources&)=delete;
    bool upload(const assets::StaticAsset &asset,std::string &error);
    void clear();
    std::vector<DrawCall> draws(const Vec3 &eye,const Vec3 &forward,float seconds,const material::Fog &fog,bool lightmaps=true,bool cull=true,
        std::span<const uint8_t> visibleNodes={},std::span<const world::SceneLight> lights={},
        const world::IndoorWorld *indoor=nullptr,size_t *activeLights=nullptr,std::span<const Vec3> nodeOffsets={},SceneDrawTiming* timing=nullptr,bool reuseQueue=true,const ScheduleView* schedule=nullptr) const;
    size_t instances()const{return items_.size();}
    size_t meshCount()const{return ownedMeshes_.size();}
    size_t textureCount()const{return ownedTextures_.size();}
private:
    struct Item {material::Material material;material::Instance instance;size_t node=0;Vec3 lo{},hi{},localLo{},localHi{};bool bounds=false;std::string id;};
    Renderer3D &r_;
    std::vector<MeshId> ownedMeshes_;
    std::vector<TextureId> ownedTextures_;
    std::vector<Item> items_;
    // Render-thread-only scratch storage. draws() is logically const, but
    // calls on the same Resources must not overlap or race with clear/upload.
    mutable material::Queue drawQueue_;
};
int run(const std::filesystem::path &path,bool walkMode=false,const std::filesystem::path& avatarPath={},bool gameplay=false,bool particleDiagnostic=false,bool audioDiagnostic=false,const benchmark::Options* bench=nullptr);
}
