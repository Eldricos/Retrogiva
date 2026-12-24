// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer/scene_viewer.h"
#include <iostream>
#include <stdexcept>
#include <set>
#include <cmath>
#include <limits>
using namespace retrogiva::viewer;
using namespace reluva;
void check(bool b,const char *m){if(!b)throw std::runtime_error(m);}
struct Mock:Renderer3D{
    unsigned next=1,attempts=0,failAt=0;std::set<unsigned> meshes,textures;
    Error createTexture(int,int,const uint8_t*,const TextureParams&,TextureId &id)override{if(++attempts==failAt)return Error::fail("test failure");id=next++;textures.insert(id);return {};}
    void destroyTexture(TextureId id)override{textures.erase(id);}
    Error createMesh(const std::vector<Vertex>&,const std::vector<uint32_t>&,MeshId &id)override{if(++attempts==failAt)return Error::fail("test failure");id=next++;meshes.insert(id);return {};}
    Error createIndexedMesh(MeshId,const std::vector<uint32_t>&,MeshId&)override{return Error::fail("unused");}
    Error setMeshIndices(MeshId,const std::vector<uint32_t>&)override{return Error::fail("unused");}
    void destroyMesh(MeshId id)override{meshes.erase(id);}
    int width()const override{return 640;}int height()const override{return 480;}std::string deviceName()const override{return "mock";}
    void beginFrame(const Mat4&,const Vec3&,Color)override{}void draw(const DrawCall&)override{}void setView(const Mat4&,const Vec3&)override{}
    void setDynamicLights(const std::vector<DynamicLight>&)override{}void setViewport(int,int,int,int)override{}void setDepthRange(float)override{}void clearDepth()override{}
    bool hasStencil()const override{return false;}void setStencilMode(StencilMode)override{}void setMirrored(bool)override{}void setGamma(float)override{}
    void endFrame(const Surface*)override{}void captureNextFrame()override{}bool takeCapture(std::vector<uint8_t>&)override{return false;}
};
retrogiva::assets::StaticAsset fixture(){
    using namespace retrogiva::assets;
    StaticAsset a;StaticPrimitive p;p.vertices.resize(3);p.indices={0,1,2};p.material=0;
    p.minimum={0,0,0};p.maximum={1,1,0};a.scene.geometry.meshes.push_back({"mesh",{p}});
    a.scene.nodes.resize(3);
    for(auto &n:a.scene.nodes){n.mesh=0;n.world=identity();n.hasBounds=true;n.minimum={0,0,0};n.maximum={1,1,0};}
    a.scene.nodes[1].mirrored=true;a.scene.nodes[1].world[0]=-1;a.scene.nodes[1].world[12]=5;
    a.scene.renderInstances={0,1};a.scene.instances={0,1,2};
    reluva::image::Image im;im.w=im.h=1;im.rgba={255,128,64,255};a.surfaces.images.push_back(im);
    ImportedTexture tex;tex.image=0;a.surfaces.textures={tex,tex};
    ImportedMaterial m;m.value.name="fixture";m.baseTexture=0;m.lightmapTexture=1;a.surfaces.materials.push_back(m);
    return a;
}
void sharing(){
    Mock r;{Resources x(r);std::string e;check(x.upload(fixture(),e),"upload");check(x.meshCount()==1&&x.textureCount()==1&&x.instances()==2,"shared resources");
    auto d=x.draws({0,0,0},{0,0,-1},0,{});check(d.size()==4&&d[0].mesh==d[2].mesh&&d[0].texture==d[1].texture,"draw handles");
    check(d[0].state.cull==Cull::kBack&&d[1].state.cull==Cull::kBack&&d[2].state.cull==Cull::kFront&&d[3].state.cull==Cull::kFront,"mirrored layers");
    d=x.draws({},{0,0,-1},0,{},false,false);check(d.size()==2&&d[1].state.cull==Cull::kNone,"toggles");
    check(x.upload(fixture(),e)&&r.meshes.size()==1&&r.textures.size()==1,"reload");}
    check(r.meshes.empty()&&r.textures.empty(),"destruction");
}
void rollback(){
    Mock r;Resources x(r);std::string e;r.failAt=2;check(!x.upload(fixture(),e)&&!e.empty()&&r.meshes.empty()&&r.textures.empty(),"partial upload rollback");
    r.failAt=0;check(x.upload(fixture(),e),"retry");auto a=fixture();a.scene.renderInstances.clear();
    check(!x.upload(a,e)&&r.meshes.empty()&&r.textures.empty(),"empty scene");
}
void camera(){
    auto a=fixture();auto c=cameraFor(a.scene);check(c.eye[2]>0,"bounds fallback");
    auto &n=a.scene.nodes[2];n.metadata.kind=retrogiva::assets::ObjectKind::player_spawn;n.world=identity();n.world[12]=2;n.world[13]=3;n.world[14]=4;
    a.scene.objects={2};c=cameraFor(a.scene);check(c.eye==Vec3{2,3,4}&&c.forward()[2]==-1,"spawn");
    c.move(1,0,0,.1f);check(c.eye[2]<4,"fly");c.reset();check(c.eye==Vec3{2,3,4},"reset");
}
void indicators(){
    using namespace retrogiva;
    world::SceneLight l;l.name="security_light";l.properties.motion=assets::LightMotion::pulse;
    l.properties.low=0;l.properties.frequency=1;
    std::vector<world::SceneLight> lights{l};
    check(indicatorFactor("security_indicator",lights,0)==0&&indicatorFactor("security_indicator",lights,.5f)==1,"synchronized pulse");
    check(indicatorFactor("other",lights,0)==1&&indicatorFactor("security_indicator",{},0)==1,"unrelated and disabled unchanged");
    auto a=fixture();a.scene.nodes[0].metadata.id="security_indicator";
    a.surfaces.materials[0].emissiveTexture=0;
    Mock r;Resources x(r);std::string e;check(x.upload(a,e),"upload emissive");
    // No room/bounds lights influence this fixture's local layer: source outside.
    lights[0].value.position={100,100,100};
    auto off=x.draws({},{0,0,-1},0,{},true,true,{},lights);
    auto on=x.draws({},{0,0,-1},.5f,{},true,true,{},lights);
    check(off.size()==5&&on.size()==6&&on[2].color[3]==1,"emission layer follows light factor");
}
void containmentEquivalence(){
    using namespace retrogiva;
    assets::StaticScene s;
    world::IndoorWorld w;
    for(int i=0;i<2;++i){
        world::Room r;r.id=world::RoomId(i+1);
        auto& b=r.boundary;b.minimum={-2,-2,-2};b.maximum={2,2,2};
        b.origin={0,0,-double(i)*4};b.inverse={1,0,0,0,1,0,0,0,1};b.rowLength={1,1,1};b.volume=64;
        w.rooms.push_back(r);
    }
    world::Portal p;p.id=1;p.from=1;p.to=2;p.normal={0,0,-1};p.distance=2;
    p.polygon={{-.5f,-.5f,-2},{.5f,-.5f,-2},{.5f,.5f,-2},{-.5f,.5f,-2}};
    w.portals.push_back(p);w.rooms[0].portals={1};w.rooms[1].portals={1};
    s.nodes.resize(8);w.nodeRooms={1,2,1,0,2,2,2,1};
    for(size_t i=0;i<s.nodes.size();++i){
        s.renderInstances.push_back(i);auto& n=s.nodes[i];n.hasBounds=true;
        float z=w.nodeRooms[i]==2?-4.f:-1.f;
        n.minimum={-.2f,-.2f,z-.2f};n.maximum={.2f,.2f,z+.2f};
    }
    s.nodes[2].maximum[0]=3; // spans room boundary
    s.nodes[4].hasBounds=false;
    s.nodes[5].metadata.kind=assets::ObjectKind::door;
    s.nodes[6].metadata.kind=assets::ObjectKind::elevator;
    s.nodes[7].minimum[2]=.5f;s.nodes[7].maximum[2]=1; // behind camera
    StaticContainment cache(s,w);
    check(cache.contains(0)&&cache.contains(1)&&!cache.contains(2)&&!cache.contains(3)&&!cache.contains(4)&&cache.contains(5)&&cache.contains(6), "containment flags");
    Camera c;
    w.setOpen(1,false);
    auto closed=selectNodes(s,w,1,c,1,true,true,&cache);
    check(!closed.rooms.unrestricted&&closed.mask==std::vector<uint8_t>{1,0,1,1,1,1,1,0},"closed portal and conservative nodes");
    for(bool open:{false,true}){
        w.setOpen(1,open);
        for(bool moving:{false,true})for(bool optimize:{false,true})
        for(float aspect:{1.f,4.f/3.f})for(auto room:{world::RoomId(0),world::RoomId(1),world::RoomId(2)})
        for(int angle=0;angle<16;++angle){
            c.eye=room==2?Vec3{0,0,-4}:Vec3{0,0,0};c.yaw=float(angle)*.3926990817f;
            auto a=selectNodes(s,w,room,c,aspect,optimize,moving);
            auto b=selectNodes(s,w,room,c,aspect,optimize,moving,&cache);
            check(a.mask==b.mask&&a.nodes==b.nodes&&a.rooms.rooms==b.rooms.rooms&&a.rooms.unrestricted==b.rooms.unrestricted&&a.rooms.traversals==b.rooms.traversals,"cached visibility equivalence");
        }
    }
    auto other=s;other.nodes[0].maximum[0]=9;
    check(!cache.matches(other,w),"different scene rejected");
    c.eye={};c.yaw=0;
    auto a=selectNodes(other,w,1,c,1,true,false);
    auto b=selectNodes(other,w,1,c,1,true,false,&cache);
    check(a.mask==b.mask&&a.nodes==b.nodes,"foreign cache fallback");
}
void materialCacheEquivalence(){
    using namespace retrogiva;
    Mock r;Resources x(r);std::string error;
    auto a=fixture();
    check(x.upload(a,error),"cache fixture upload");
    SceneDrawTiming stats;
    x.draws({},{0,0,-1},0,{},true,true,{}, {},nullptr,nullptr,{},&stats,false);
    check(stats.cacheVisible==2&&stats.cacheEligible==2&&stats.cacheFallbacks==2&&stats.cacheHits==0&&stats.cacheRebuilds==0&&stats.cacheTemplateBytes==0,"disabled cache counters");
    x.draws({},{0,0,-1},0,{},true,true,{}, {},nullptr,nullptr,{},&stats,true);
    check(stats.cacheVisible==2&&stats.cacheEligible==2&&stats.cacheRebuilds==2&&stats.cacheHits==0&&stats.cacheFallbacks==0&&stats.cacheTemplateBytes>=4*sizeof(DrawCall),"cold cache counters");
    x.draws({},{0,0,-1},1,{},true,true,{}, {},nullptr,nullptr,{},&stats,true);
    check(stats.cacheHits==2&&stats.cacheRebuilds==0,"warm cache counters");
    x.draws({},{0,0,-1},1,{},false,true,{}, {},nullptr,nullptr,{},&stats,true);
    check(stats.cacheRebuilds==2&&stats.cacheHits==0,"toggle invalidation counters");
    std::vector<world::SceneLight> lights(1);
    lights[0].name="test_light";lights[0].value.position={.5f,.5f,0};lights[0].value.radius=3;
    std::vector<Vec3> offsets(3);
    auto compare=[&](float t,const material::Fog& fog,bool maps,bool cull,bool lit,bool moved){
        offsets[0]=moved?Vec3{2,0,0}:Vec3{};
        auto sources=lit?std::span<const world::SceneLight>(lights):std::span<const world::SceneLight>{};
        size_t cachedLights=0,referenceLights=0;
        auto cached=x.draws({},{0,0,-1},t,fog,maps,cull,{},sources,nullptr,&cachedLights,offsets,nullptr,true);
        auto reference=x.draws({},{0,0,-1},t,fog,maps,cull,{},sources,nullptr,&referenceLights,offsets,nullptr,false);
        check(cached.size()==reference.size()&&cachedLights==referenceLights,"material cache count");
        for(size_t k=0;k<cached.size();++k){
            const auto& p=cached[k];const auto& q=reference[k];
            check(p.mesh==q.mesh&&p.texture==q.texture&&p.firstIndex==q.firstIndex&&p.indexCount==q.indexCount&&
                p.model==q.model&&p.time==q.time&&p.color==q.color&&p.postRow0==q.postRow0&&p.postRow1==q.postRow1&&
                p.texGen==q.texGen&&p.rgbSource==q.rgbSource&&p.fogOverlay==q.fogOverlay&&p.fogColor==q.fogColor&&
                p.fogNear==q.fogNear&&p.fogFar==q.fogFar&&p.fogDensity==q.fogDensity&&
                p.vertexLightCount==q.vertexLightCount&&p.state.cull==q.state.cull&&p.state.src==q.state.src&&
                p.state.dst==q.state.dst&&p.state.depthWrite==q.state.depthWrite&&p.state.depthEqual==q.state.depthEqual,
                "material cache reference fields");
        }
    };
    for(bool maps:{false,true})for(bool cull:{false,true})for(bool fogged:{false,true}){
        material::Fog fog=fogged?material::Fog{{.1f,.2f,.3f},1,10}:material::Fog{};
        compare(0,fog,maps,cull,false,false);compare(2,fog,maps,cull,false,false);
        compare(3,fog,maps,cull,true,false);compare(4,fog,maps,cull,false,true);
        compare(5,fog,maps,cull,false,false);
    }
    compare(std::numeric_limits<float>::infinity(),{},true,true,false,false);
    a.surfaces.materials[0].value.uvScroll={.25f,0};
    check(x.upload(a,error),"animated reload");compare(1,{},true,true,false,false);compare(2,{},true,true,false,false);
    a.surfaces.materials[0].value.uvScroll={0,0};a.surfaces.materials[0].emissiveTexture=0;
    check(x.upload(a,error),"emissive reload");compare(1,{},true,true,false,false);compare(2,{},true,true,false,false);
}
void visibility(){
    materialCacheEquivalence();
    containmentEquivalence();
    Mock r;Resources x(r);std::string e;check(x.upload(fixture(),e),"upload");
    std::vector<uint8_t> mask{0,1,1};
    auto d=x.draws({},{0,0,-1},0,{},true,true,mask);
    check(d.size()==2&&d[0].state.cull==Cull::kFront&&d[1].state.cull==Cull::kFront,"filter every material pass");
    SceneDrawTiming timing;timing.lightingMs=timing.materialMs=timing.orderingMs=-1;
    auto profiled=x.draws({},{0,0,-1},0,{},true,true,mask,{},nullptr,nullptr,{},&timing);
    check(profiled.size()==d.size(),"profiled draw count");
    for(size_t i=0;i<d.size();++i)check(profiled[i].mesh==d[i].mesh&&profiled[i].texture==d[i].texture&&profiled[i].state.cull==d[i].state.cull,"profiled draw order");
    check(timing.lightingMs>=0&&timing.materialMs>=0&&timing.orderingMs>=0,"profile timing reset");
    mask={1};check(x.draws({},{0,0,-1},0,{},true,true,mask).size()==4,"short mask conservative");
    check(x.draws({},{0,0,-1},0,{}).size()==4,"unrestricted");
}
int main(int argc,char **argv){try{if(argc!=2)return 2;std::string_view t=argv[1];if(t=="sharing")sharing();else if(t=="rollback")rollback();else if(t=="camera")camera();else if(t=="visibility")visibility();else if(t=="indicators")indicators();else return 2;return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
