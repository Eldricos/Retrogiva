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
void visibility(){
    Mock r;Resources x(r);std::string e;check(x.upload(fixture(),e),"upload");
    std::vector<uint8_t> mask{0,1,1};
    auto d=x.draws({},{0,0,-1},0,{},true,true,mask);
    check(d.size()==2&&d[0].state.cull==Cull::kFront&&d[1].state.cull==Cull::kFront,"filter every material pass");
    mask={1};check(x.draws({},{0,0,-1},0,{},true,true,mask).size()==4,"short mask conservative");
    check(x.draws({},{0,0,-1},0,{}).size()==4,"unrestricted");
}
int main(int argc,char **argv){try{if(argc!=2)return 2;std::string_view t=argv[1];if(t=="sharing")sharing();else if(t=="rollback")rollback();else if(t=="camera")camera();else if(t=="visibility")visibility();else if(t=="indicators")indicators();else return 2;return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
