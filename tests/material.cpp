// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/material.h"
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <limits>
using namespace retrogiva::material;
void check(bool b,const char *msg){if(!b)throw std::runtime_error(msg);}
Material fixture(){Material m;m.name="fixture";m.base=10;return m;}
Instance instance(MeshId mesh=1,float z=0){Instance i;i.mesh=mesh;i.indexCount=6;i.center={0,0,z};return i;}
void validation(){
    auto m=fixture();check(valid(m),"default");m.name.clear();check(!valid(m),"empty name");
    m=fixture();m.cutoff=1.1f;check(!valid(m),"cutoff");m=fixture();m.tint[0]=std::numeric_limits<float>::quiet_NaN();check(!valid(m),"nan");
    m=fixture();m.surface=SurfaceMode::cutout;m.lightmap=3;check(!valid(m),"masked multipass");
    m=fixture();m.lighting=Lighting::directional;m.direction={0,0,0};check(!valid(m),"direction");
    check(passes(fixture(),Instance{},0).empty(),"empty geometry");
}
void library(){
    Library l;auto m=fixture();auto id=l.add(m);check(id==1&&l.find(id)&&l.find("fixture")==id,"lookup");
    check(l.add(m)==0&&!l.find(0)&&!l.find(2),"duplicate and invalid");m.name="second";check(l.add(m)==2&&l.find(1)->name=="fixture","stable ids");
}
void blending(){
    auto m=fixture();auto i=instance();auto p=passes(m,i,0);
    check(p.size()==1&&p[0].state.depthWrite&&p[0].state.src==Blend::kOne&&p[0].rgbSource==ColorSource::kVertex,"opaque");
    m.surface=SurfaceMode::cutout;m.cutoff=.3f;p=passes(m,i,0);check(p[0].state.alphaTest==AlphaTest::kCompare&&p[0].alphaRef==.3f&&p[0].state.depthWrite,"cutout");
    m.surface=SurfaceMode::translucent;p=passes(m,i,0);check(!p[0].state.depthWrite&&p[0].state.dst==Blend::kOneMinusSrcAlpha,"alpha");
    m.surface=SurfaceMode::additive;p=passes(m,i,0,{{1,1,1},1,9});check(p[0].state.dst==Blend::kOne&&!p[0].state.depthWrite&&p[0].fogColor==Vec3{},"additive");
}
void lighting(){
    auto m=fixture();m.lighting=Lighting::unlit;check(passes(m,instance(),0)[0].rgbSource==ColorSource::kConstant,"unlit");
    m.lighting=Lighting::directional;m.direction={0,3,4};auto p=passes(m,instance(),0);
    check(p[0].rgbSource==ColorSource::kLighting&&std::abs(p[0].lightDirection[1]-.6f)<1e-5f,"direction normalized");
}
void layers(){
    auto m=fixture();m.lightmap=11;m.environment=12;m.emissive=13;
    auto p=passes(m,instance(),0,{{.1f,.2f,.3f},1,10});
    check(p.size()==5&&p[0].fogFar==0&&p[4].fogOverlay&&p[4].fogFar==10,"layer count and final fog");
    check(p[1].texture==11&&p[1].texGen==TexGen::kUv2&&p[1].state.src==Blend::kDstColor,"lightmap");
    check(p[2].texGen==TexGen::kEnvironment&&p[2].color[3]==m.reflection&&p[3].texture==13,"reflection emission");
    for(size_t k=1;k<p.size();++k)check(p[k].state.depthEqual&&!p[k].state.depthWrite,"secondary depth");
}
void animation(){
    auto m=fixture();m.uvScroll={.25f,-.5f};auto p=passes(m,instance(),2);
    check(p[0].postRow0[2]==.5f&&p[0].postRow1[2]==-1.f,"scroll");
    m.uvScroll={0,0};m.uvRotation=1.57079632679f;p=passes(m,instance(),0);
    check(std::abs(p[0].postRow0[1]+1)<1e-5f&&std::abs(p[0].postRow0[2]-1)<1e-5f,"centered rotation");
}
void ordering(){
    Queue q;auto m=fixture();m.surface=SurfaceMode::translucent;
    check(q.add(m,instance(1,-2),0)&&q.add(m,instance(2,-8),0)&&q.add(m,instance(3,-8),0),"queue alpha");
    m.surface=SurfaceMode::opaque;m.lightmap=4;check(q.add(m,instance(4,-3),0),"queue opaque");
    auto d=q.ordered({0,0,0},{0,0,-1});check(d.size()==5&&d[0].mesh==4&&d[1].mesh==4&&d[2].mesh==2&&d[3].mesh==3&&d[4].mesh==1,"group and stable depth order");
    q.clear();check(q.ordered({},{0,0,-1}).empty(),"clear");
}
int main(int argc,char**argv){try{if(argc!=2)return 2;std::string_view t=argv[1];
    if(t=="validation")validation();else if(t=="library")library();else if(t=="blending")blending();else if(t=="lighting")lighting();else if(t=="layers")layers();else if(t=="animation")animation();else if(t=="ordering")ordering();else return 2;
    return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
