// SPDX-License-Identifier: GPL-3.0-or-later
#include "world/scene_lights.h"
#include <iostream>
#include <stdexcept>
#include <cmath>
using namespace retrogiva;
using namespace reluva::gfx;
void check(bool v,const char *m){if(!v)throw std::runtime_error(m);}
void metadata(){
    assets::ObjectMetadata m;std::string e;
    check(assets::parseObjectMetadata(R"({"rg_version":1,"rg_kind":"point_light","rg_id":"lamp","rg_light_r":0.25,"rg_light_motion":"pulse"})",m,e),"parse");
    check(!m.visible&&m.light.color[0]==.25f&&m.light.motion==assets::LightMotion::pulse,"properties");
    for(auto j:{R"({"rg_version":1,"rg_kind":"point_light","rg_id":"l","rg_light_radius":0})",R"({"rg_version":1,"rg_kind":"point_light","rg_id":"l","rg_light_hz":61})",R"({"rg_version":1,"rg_kind":"point_light","rg_id":"l","rg_visible":1})",R"({"rg_version":1,"rg_kind":"room","rg_id":"r","rg_light_r":1})"})
        check(!assets::parseObjectMetadata(j,m,e),"invalid light metadata");
    assets::StaticScene s;s.nodes.resize(1);auto &n=s.nodes[0];n.active=true;n.world=identity();n.world[12]=2;
    check(assets::parseObjectMetadata(R"({"rg_version":1,"rg_kind":"point_light","rg_id":"lamp"})",n.metadata,e)&&assets::resolveObjectMetadata(s,e),"resolve");
    world::IndoorWorld w;w.nodeRooms={3};auto ls=world::sceneLights(s,w);
    check(ls.size()==1&&ls[0].room==3&&ls[0].value.position[0]==2&&s.renderInstances.empty(),"scene light");
}
void animation(){
    world::SceneLight l;l.properties.motion=assets::LightMotion::pulse;l.properties.frequency=1;l.properties.low=.25f;
    check(std::abs(world::lightFactor(l,0)-.25f)<.0001f&&std::abs(world::lightFactor(l,.5f)-1)<.0001f,"pulse endpoints");
    l.properties.motion=assets::LightMotion::flicker;l.seed=7;
    float x=world::lightFactor(l,.21f);check(x>=.25f&&x<=1&&x==world::lightFactor(l,.21f),"deterministic flicker");
}
void selection(){
    std::vector<world::SceneLight> ls(10);
    for(size_t i=0;i<ls.size();++i){ls[i].room=1;ls[i].value.position={float(i)*.1f,0,0};ls[i].value.radius=3;}
    ls[0].room=2;ls[1].value.position={100,0,0};ls[2].room=0;
    auto out=world::lightsFor(ls,1,{-1,-1,-1},{1,1,1},0);
    check(out.size()==6&&out[0].position[0]==.2f,"room sphere budget stable");
    check(world::lightsFor(ls,2,{-1,-1,-1},{1,1,1},0).size()==2,"other room plus global");
}
void composition(){
    material::Material m;m.name="test";m.base=1;m.lightmap=2;m.emissive=3;m.additiveLocalLights=true;
    m.lights.push_back({{0,1,0},{1,.5f,.2f},4,.8f});material::Instance i;i.mesh=1;i.indexCount=3;
    auto d=material::passes(m,i,0,{{.1f,.2f,.3f},1,10});
    check(d.size()==5&&d[1].texture==2&&d[2].texture==1&&d[3].texture==3&&d[4].fogOverlay,"base bake local emission fog");
    check(d[2].vertexLightCount==1&&d[2].state.src==Blend::kOne&&d[2].state.dst==Blend::kOne&&d[2].state.depthEqual&&!d[2].state.depthWrite,"additive pass");
    m.lights.clear();check(material::passes(m,i,0).size()==3,"no light layer");
}
int main(int argc,char **argv){try{if(argc!=2)return 2;std::string_view t=argv[1];if(t=="metadata")metadata();else if(t=="animation")animation();else if(t=="selection")selection();else if(t=="composition")composition();else return 2;return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
