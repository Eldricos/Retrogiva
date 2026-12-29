// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/material.h"
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <limits>
#include <algorithm>
#include <random>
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
    check(p.size()==1&&p[0].state.depthWrite&&p[0].state.src==Blend::kOne&&p[0].rgbSource==ColorSource::kVertex&&p[0].materialPass==MaterialPass::opaqueBase,"opaque");
    m.surface=SurfaceMode::cutout;m.cutoff=.3f;p=passes(m,i,0);check(p[0].state.alphaTest==AlphaTest::kCompare&&p[0].alphaRef==.3f&&p[0].state.depthWrite&&p[0].materialPass==MaterialPass::cutoutBase,"cutout");
    m.surface=SurfaceMode::translucent;p=passes(m,i,0);check(!p[0].state.depthWrite&&p[0].state.dst==Blend::kOneMinusSrcAlpha&&p[0].materialPass==MaterialPass::translucentBase,"alpha");
    m.surface=SurfaceMode::additive;p=passes(m,i,0,{{1,1,1},1,9});check(p[0].state.dst==Blend::kOne&&!p[0].state.depthWrite&&p[0].fogColor==Vec3{}&&p[0].materialPass==MaterialPass::additiveBase,"additive");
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
    check(p[0].materialPass==MaterialPass::opaqueBase&&p[1].materialPass==MaterialPass::lightmap&&p[2].materialPass==MaterialPass::environment&&p[3].materialPass==MaterialPass::emissive&&p[4].materialPass==MaterialPass::fogOverlay,"layer tags");
}
void animation(){
    auto m=fixture();m.uvScroll={.25f,-.5f};auto p=passes(m,instance(),2);
    check(p[0].postRow0[2]==.5f&&p[0].postRow1[2]==-1.f,"scroll");
    m.uvScroll={0,0};m.uvRotation=1.57079632679f;p=passes(m,instance(),0);
    check(std::abs(p[0].postRow0[1]+1)<1e-5f&&std::abs(p[0].postRow0[2]-1)<1e-5f,"centered rotation");
}
// Independent reconstruction of the previous queue ordering, using the
// public pass generator and original stable depth comparator.
void orderingReference(){
    struct Entry {Material material;Instance object;float time;Fog fog;};
    std::mt19937 rng(0x5247);
    std::vector<Entry> entries;
    Queue q;
    for(unsigned k=0;k<128;++k){
        auto m=fixture();m.base=10+k;m.surface=static_cast<SurfaceMode>(k%4);
        if(m.surface==SurfaceMode::opaque){m.lightmap=500+k;m.emissive=800+k;m.environment=1000+k;}
        m.uvScroll={.125f,-.25f};
        auto i=instance(k+1,float(int(rng()%9)-4));i.center[0]=float(int(rng()%7)-3);i.mirrored=k%2!=0;
        Entry e{m,i,float(k)*.125f,{{.1f,.2f,.3f},1,10}};
        check(q.add(e.material,e.object,e.time,e.fog),"reference queue add");
        entries.push_back(e);
    }
    check(!q.add(fixture(),Instance{},0),"invalid queue add");
    auto compare=[&](Vec3 eye,Vec3 forward,bool sortable){
        std::vector<const Entry*> opaque,blended;
        for(const auto& e:entries)(transparent(e.material.surface)?blended:opaque).push_back(&e);
        auto depth=[&](const Entry* e){double d=0;for(int k=0;k<3;++k)d+=(double(e->object.center[k])-eye[k])*forward[k];return d;};
        if(sortable)std::stable_sort(blended.begin(),blended.end(),[&](auto a,auto b){return depth(a)>depth(b);});
        std::vector<DrawCall> expected;
        for(auto list:{&opaque,&blended})for(auto e:*list){
            auto p=passes(e->material,e->object,e->time,e->fog);expected.insert(expected.end(),p.begin(),p.end());
        }
        auto actual=q.ordered(eye,forward);
        check(actual.size()==expected.size(),"reference draw count");
        for(size_t k=0;k<actual.size();++k){
            const auto& a=actual[k];const auto& b=expected[k];
            check(a.materialPass==b.materialPass&&a.mesh==b.mesh&&a.firstIndex==b.firstIndex&&a.indexCount==b.indexCount&&a.model==b.model&&a.texture==b.texture&&a.texGen==b.texGen&&a.color==b.color&&a.time==b.time&&a.postRow0==b.postRow0&&a.postRow1==b.postRow1&&a.rgbSource==b.rgbSource&&a.alphaSource==b.alphaSource&&a.fogColor==b.fogColor&&a.fogNear==b.fogNear&&a.fogFar==b.fogFar&&a.fogOverlay==b.fogOverlay&&a.state.cull==b.state.cull&&a.state.src==b.state.src&&a.state.dst==b.state.dst&&a.state.depthWrite==b.state.depthWrite&&a.state.depthEqual==b.state.depthEqual&&a.state.alphaTest==b.state.alphaTest&&a.alphaRef==b.alphaRef&&a.alphaFunc==b.alphaFunc,"reference pass order and fields");
        }
    };
    compare({},{0,0,-1},true);compare({2,1,3},{1,0,1},true);compare({},{0,0,0},true);
    compare({std::numeric_limits<float>::quiet_NaN(),0,0},{0,0,-1},false);
    compare({},{0,std::numeric_limits<float>::infinity(),0},false);
    for(int k=0;k<32;++k)compare({float(k),0,0},{float(int(rng()%7)-3),0,float(int(rng()%7)-3)},true);
    q.clear();check(q.ordered({},{0,0,-1}).empty(),"reference clear");
    check(q.add(fixture(),instance(),0)&&q.ordered({},{0,0,-1}).size()==1,"reuse after clear");
}
void ordering(){
    orderingReference();
    // Force repeated growth, invalid insertion between valid groups, and reuse.
    Queue storage;storage.reserve(1,1);
    auto layered=fixture();layered.lightmap=11;layered.environment=12;layered.emissive=13;
    const Fog fog{{.1f,.2f,.3f},1,10};
    for(unsigned k=1;k<=257;++k){
        check(storage.add(layered,instance(k),0,fog),"contiguous append");
        auto invalid=layered;invalid.uvScroll[0]=std::numeric_limits<float>::max();
        check(!storage.add(invalid,instance(999),2,fog),"late validation rejects without append");
    }
    auto all=storage.ordered({},{0,0,-1});
    check(all.size()==257*5,"contiguous group count");
    for(size_t k=0;k<257;++k){
        const size_t j=k*5;
        check(all[j].mesh==k+1&&all[j].texture==10&&all[j+1].texture==11&&all[j+2].texture==12&&all[j+3].texture==13&&all[j+4].fogOverlay,"contiguous group sequence");
    }
    storage.clear();check(storage.ordered({},{0,0,-1}).empty(),"contiguous clear");
    check(storage.add(fixture(),instance(42),0),"contiguous reuse");
    all=storage.ordered({},{0,0,-1});check(all.size()==1&&all[0].mesh==42,"no stale passes");
    Queue q;auto m=fixture();m.surface=SurfaceMode::translucent;
    check(q.add(m,instance(1,-2),0)&&q.add(m,instance(2,-8),0)&&q.add(m,instance(3,-8),0),"queue alpha");
    m.surface=SurfaceMode::opaque;m.lightmap=4;check(q.add(m,instance(4,-3),0),"queue opaque");
    auto d=q.ordered({0,0,0},{0,0,-1});check(d.size()==5&&d[0].mesh==4&&d[1].mesh==4&&d[2].mesh==2&&d[3].mesh==3&&d[4].mesh==1,"group and stable depth order");
    q.clear();check(q.ordered({},{0,0,-1}).empty(),"clear");
    // Compare a reused queue with a newly constructed queue each frame,
    // alternating empty and mixed opaque/transparent frames and camera axes.
    for(unsigned frame=0;frame<64;++frame){
        q.clear();Queue fresh;
        for(unsigned k=0;k<frame%9;++k){
            auto mat=fixture();mat.surface=static_cast<SurfaceMode>(k%4);
            if(mat.surface==SurfaceMode::opaque)mat.lightmap=7;
            auto inst=instance(k+1,float(int(k%3)-1));
            check(q.add(mat,inst,float(frame))&&fresh.add(mat,inst,float(frame)),"reused mixed add");
        }
        const Vec3 forward{0,0,frame%2?1.f:-1.f};
        auto reused=q.ordered({},forward),expected=fresh.ordered({},forward);
        check(reused.size()==expected.size(),"reused mixed count");
        for(size_t k=0;k<reused.size();++k){
            const auto& a=reused[k];const auto& b=expected[k];
            check(a.mesh==b.mesh&&a.texture==b.texture&&a.texGen==b.texGen&&a.time==b.time&&
                a.state.src==b.state.src&&a.state.dst==b.state.dst&&a.state.depthWrite==b.state.depthWrite&&
                a.state.depthEqual==b.state.depthEqual,"reused mixed pass order and state");
        }
    }
}
void scheduling(){
    auto m=fixture();m.lightmap=11;
    Queue q;ScheduleStats stats;
    const auto vp=identity();
    auto rect=[&](float x){
        auto model=identity();model[12]=x;
        return projectBounds({-.1f,-.1f,.5f},{.1f,.1f,.5f},model,vp,640,480);
    };
    const auto left=rect(-.6f),right=rect(.6f),middle=rect(0);
    check(separated(left,right)&&separated(left,middle),"disjoint projection");
    check(!projectBounds({-1,-1,-.1f},{1,1,.5f},identity(),vp,640,480).valid,"near plane barrier");
    check(!projectBounds({0,0,.5f},{1,1,.5f},identity(),vp,0,480).valid,"invalid viewport");
    auto bad=identity();bad[0]=std::numeric_limits<float>::infinity();
    check(!projectBounds({0,0,.5f},{1,1,.5f},bad,vp,640,480).valid,"nonfinite barrier");
    auto add=[&](MeshId id,ScreenBounds b){check(q.add(m,instance(id),0,{},b),"schedule add");};
    add(1,left);add(2,right);add(3,right);add(4,{});
    auto reference=q.ordered({}, {0,0,-1});auto sorted=q.ordered({}, {0,0,-1},&stats);
    check(reference.size()==8&&sorted.size()==8,"schedule draw count");
    check(sorted[0].mesh==1&&sorted[1].mesh==2&&sorted[2].mesh==1&&sorted[3].mesh==2&&
          sorted[4].mesh==3&&sorted[5].mesh==3&&sorted[6].mesh==4&&sorted[7].mesh==4,"disjoint only");
    check(stats.eligibleGroups==3&&stats.groupedGroups==2&&stats.batches==1&&stats.groupedDraws==4,"schedule stats");
    q.clear();add(1,left);add(2,left);sorted=q.ordered({}, {0,0,-1},&stats);
    check(stats.groupedGroups==0&&sorted[1].mesh==1,"overlap barrier");
    q.clear();add(1,left);auto alpha=m;alpha.lightmap=0;alpha.surface=SurfaceMode::translucent;
    check(q.add(alpha,instance(9),0,{},middle),"transparent barrier");add(2,right);
    sorted=q.ordered({}, {0,0,-1},&stats);
    check(stats.groupedGroups==0&&sorted[1].mesh==1&&sorted.back().mesh==9,"transparent order");
}
int main(int argc,char**argv){try{if(argc!=2)return 2;std::string_view t=argv[1];
    if(t=="validation")validation();else if(t=="library")library();else if(t=="blending")blending();else if(t=="lighting")lighting();else if(t=="layers")layers();else if(t=="animation")animation();else if(t=="ordering")ordering();else if(t=="scheduling")scheduling();else return 2;
    return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
