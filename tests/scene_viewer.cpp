// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer/scene_viewer.h"
#include <iostream>
#include <stdexcept>
#include <set>
#include <cmath>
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
    // Fresh passes must reflect time, moving transforms and fog on every draw.
    std::vector<Vec3> offsets(3);offsets[0]={2,0,0};
    const retrogiva::material::Fog fog{{.1f,.2f,.3f},1,10};
    d=x.draws({},{0,0,-1},2,fog,true,true,{}, {},nullptr,nullptr,offsets);
    check(d.size()==6&&d[0].model[12]==2&&d[1].model[12]==2&&d[2].model[12]==2&&
        d[3].model[12]==5&&d[2].fogOverlay&&d[2].fogFar==10&&d[5].fogOverlay,"moving layered fog");
    for(const auto& pass:d)check(pass.time==2,"fresh frame time");
    d=x.draws({},{0,0,-1},3,{},true,true);
    check(d.size()==4&&d[0].model[12]==0&&d[2].model[12]==5&&d[0].time==3&&!d[0].fogOverlay,"no stale transform or fog");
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
    const auto freshOff=x.draws({},{0,0,-1},0,{},true,true,{},lights,nullptr,nullptr,{},nullptr,false);
    const auto freshOn=x.draws({},{0,0,-1},.5f,{},true,true,{},lights,nullptr,nullptr,{},nullptr,false);
    check(freshOff.size()==off.size()&&freshOn.size()==on.size()&&freshOn[2].color==on[2].color,"fresh queue indicator animation");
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
void visibility(){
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
    // Exercise shrinking, empty and growing visible sets on the same queue.
    auto retained=x.draws({},{0,0,-1},1,{});
    const auto oldMesh=retained[0].mesh,oldTexture=retained[0].texture;
    for(unsigned frame=2;frame<66;++frame){
        const std::vector<uint8_t> nextMask{uint8_t((frame&1)!=0),uint8_t((frame&2)!=0),0};
        const bool maps=(frame&4)!=0,cull=(frame&8)!=0;
        const bool fogged=(frame&16)!=0;
        const retrogiva::material::Fog fog=fogged?retrogiva::material::Fog{{.1f,.2f,.3f},1,10}:retrogiva::material::Fog{};
        std::vector<Vec3> offsets(3);offsets[0]={float(frame),0,0};
        const auto next=x.draws({},{0,0,-1},float(frame),fog,maps,cull,nextMask,{},nullptr,nullptr,offsets);
        const auto fresh=x.draws({},{0,0,-1},float(frame),fog,maps,cull,nextMask,{},nullptr,nullptr,offsets,nullptr,false);
        check(fresh.size()==next.size(),"fresh versus reused count");
        for(size_t k=0;k<next.size();++k){
            const auto& a=next[k];const auto& b=fresh[k];
            check(a.mesh==b.mesh&&a.texture==b.texture&&a.firstIndex==b.firstIndex&&a.indexCount==b.indexCount&&
                a.model==b.model&&a.time==b.time&&a.color==b.color&&a.texGen==b.texGen&&a.postRow0==b.postRow0&&a.postRow1==b.postRow1&&
                a.fogOverlay==b.fogOverlay&&a.fogColor==b.fogColor&&a.fogNear==b.fogNear&&a.fogFar==b.fogFar&&a.fogDensity==b.fogDensity&&
                a.state.cull==b.state.cull&&a.state.src==b.state.src&&a.state.dst==b.state.dst&&a.state.depthWrite==b.state.depthWrite&&
                a.state.depthEqual==b.state.depthEqual,"fresh versus reused pass fields");
        }
        const size_t perGroup=maps?(fogged?3:2):1;
        check(next.size()==size_t(nextMask[0]+nextMask[1])*perGroup,"reused queue visible count");
        size_t j=0;
        for(size_t node=0;node<2;++node)if(nextMask[node]){
            for(size_t p=0;p<perGroup;++p){
                const auto& call=next[j++];
                check(call.mesh==oldMesh&&call.time==float(frame)&&call.model[12]==(node?5.f:float(frame)),"reused queue fresh geometry and time");
                check(call.state.cull==(cull?(node?Cull::kFront:Cull::kBack):Cull::kNone),"reused queue cull state");
                check(call.fogOverlay==(maps&&fogged&&p==2),"reused queue fog pass");
                check(call.texGen==(maps&&p==1?TexGen::kUv2:TexGen::kUv),"reused queue pass order");
            }
        }
    }
    check(retained.size()==4&&retained[0].time==1&&retained[0].model[12]==0,"prior returned draws independent");
    x.clear();check(x.draws({},{0,0,-1},0,{}).empty()&&r.meshes.empty()&&r.textures.empty(),"queue clear releases scene");
    auto smaller=fixture();smaller.scene.renderInstances={1};
    check(x.upload(smaller,e),"reused queue smaller reload");
    auto reloaded=x.draws({},{0,0,-1},70,{});
    check(reloaded.size()==2&&reloaded[0].mesh!=oldMesh&&reloaded[0].texture!=oldTexture&&reloaded[0].model[12]==5,"no old handles after reload");
    auto bad=fixture();bad.scene.renderInstances.clear();
    check(!x.upload(bad,e)&&x.draws({},{0,0,-1},0,{}).empty(),"no draws after failed reload");
}
int main(int argc,char **argv){try{if(argc!=2)return 2;std::string_view t=argv[1];if(t=="sharing")sharing();else if(t=="rollback")rollback();else if(t=="camera")camera();else if(t=="visibility")visibility();else if(t=="indicators")indicators();else return 2;return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
