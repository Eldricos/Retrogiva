// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/atmosphere.h"
#include "graphics/material.h"
#include <stdexcept>
#include <iostream>
#include <string_view>
using namespace retrogiva::atmosphere;
void check(bool b,const char *m){if(!b)throw std::runtime_error(m);}
void fog(){
    Fog f{{.1f,.2f,.3f},2,10};check(valid(f)&&enabled(f)&&amount(f,2)==0&&amount(f,6)==.5f&&amount(f,20)==1,"linear");
    f.farDistance=0;f.density=.5f;check(std::abs(amount(f,4)-.63212056f)<1e-5f,"exponential");
    f.density=-1;check(!valid(f)&&amount(f,4)==0,"invalid");
}
void lights(){
    std::vector<Light> ls;
    for(int i=8;i>=1;--i)ls.push_back({{float(i),0,0},{1,.5f,0},2,1});
    ls.push_back({{}, {1,1,1},0,1});
    auto a=selectLights(ls,{0,0,0});check(a.size()==6&&a.front().position[0]==1&&a.back().position[0]==6,"rank and cap");
}
void flicker(){
    Flicker f{.4f,.9f,5,17};for(int i=0;i<100;++i){float v=intensity(f,i*.01f);check(v>=.4f&&v<=.9f&&v==intensity(f,i*.01f),"deterministic range");}
    check(std::abs(intensity(f,.2f-.00001f)-intensity(f,.2f+.00001f))<.001f,"continuous");
}
void steam(){
    Steam s{{0,0,0},1,.4f,{.5f,.6f,.7f}};auto v=volume(s);
    check(v.radius==1&&v.fog==.4f&&v.color[0]==.2f,"premultiplied");
    check(std::abs(volumeGlow({-2,0,0},{2,0,0},v)-1)<1e-5f,"through sphere");
    s.radius=0;check(!valid(s)&&volume(s).radius==0,"reject");
}
void composition(){
    retrogiva::material::Material m;m.name="test";m.lightmap=2;m.emissive=3;m.animatedEmission=true;m.flicker={.5f,.5f,2,1};
    retrogiva::material::Instance i;i.mesh=1;i.indexCount=6;
    auto p=retrogiva::material::passes(m,i,1,{{.2f,.3f,.4f},1,0,.2f});
    check(p.size()==4&&p[0].fogDensity==0&&p[1].fogDensity==0&&p[2].color[3]==.5f&&p[3].fogOverlay&&p[3].fogDensity==.2f,"fog once after layers");
    check(p[3].state.depthEqual&&!p[3].state.depthWrite&&p[3].state.src==Blend::kSrcAlpha&&p[3].state.dst==Blend::kOneMinusSrcAlpha,"fog blend");
    m.lightmap=0;m.emissive=0;m.lighting=retrogiva::material::Lighting::local;m.lights={{{1,2,3},{1,1,1},5,.8f}};
    p=retrogiva::material::passes(m,i,0);check(p.size()==1&&p[0].vertexLightCount==1&&p[0].surfaceLighting,"local light");
}
int main(int argc,char **argv){try{if(argc!=2)return 2;std::string_view t=argv[1];if(t=="fog")fog();else if(t=="lights")lights();else if(t=="flicker")flicker();else if(t=="steam")steam();else if(t=="composition")composition();else return 2;return 0;}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
