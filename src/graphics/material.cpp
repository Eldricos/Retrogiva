// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/material.h"
#include <algorithm>
#include <cmath>
#include <limits>
namespace retrogiva::material {
namespace {
template<class A> bool finite(const A &a){return std::all_of(a.begin(),a.end(),[](float v){return std::isfinite(v);});}
bool unit(float x){return std::isfinite(x)&&x>=0&&x<=1;}
void uv(DrawCall &d,const Material &m,float t){
    float angle=m.uvRotation+m.uvSpin*t,c=std::cos(angle),s=std::sin(angle);
    float a=c*m.uvScale[0],b=-s*m.uvScale[1],e=s*m.uvScale[0],f=c*m.uvScale[1];
    d.postRow0={a,b,0.5f-0.5f*(a+b)+m.uvOffset[0]+m.uvScroll[0]*t};
    d.postRow1={e,f,0.5f-0.5f*(e+f)+m.uvOffset[1]+m.uvScroll[1]*t};
}
void additive(DrawCall &d){
    d.state.src=Blend::kSrcAlpha;d.state.dst=Blend::kOne;
    d.state.depthWrite=false;d.fogColor={0,0,0};
}
}
bool transparent(SurfaceMode mode){return mode==SurfaceMode::translucent||mode==SurfaceMode::additive;}
bool valid(const Material &m){
    if(m.name.empty()||!finite(m.tint)||!finite(m.ambient)||!finite(m.directed)||!finite(m.direction)||
       !finite(m.emissionTint)||!std::all_of(m.emissionTint.begin(),m.emissionTint.end(),unit)||!finite(m.uvScale)||!finite(m.uvOffset)||!finite(m.uvScroll)||
       !std::isfinite(m.uvRotation)||!std::isfinite(m.uvSpin)||!unit(m.cutoff)||!unit(m.reflection)||!unit(m.emission)||
       !std::all_of(m.tint.begin(),m.tint.end(),unit)||m.uvScale[0]==0||m.uvScale[1]==0)return false;
    if(m.animatedEmission&&!atmosphere::valid(m.flicker))return false;
    if(!std::all_of(m.lights.begin(),m.lights.end(),[](const auto& l){return atmosphere::valid(l);}))return false;
    switch(m.lighting){case Lighting::unlit:case Lighting::vertexColor:case Lighting::local:break;case Lighting::directional:
        if(m.direction[0]==0&&m.direction[1]==0&&m.direction[2]==0)return false;break;default:return false;}
    switch(m.surface){case SurfaceMode::opaque:case SurfaceMode::cutout:case SurfaceMode::translucent:case SurfaceMode::additive:break;default:return false;}
    // Secondary passes require an opaque, depth-writing base. Cutouts need
    // matching masks on every pass; translucent multipass is not supported.
    if(m.surface!=SurfaceMode::opaque&&(m.lightmap||m.environment||m.emissive||m.additiveLocalLights))return false;
    return true;
}
static bool appendPasses(std::vector<DrawCall>& out,const Material &m,const Instance &i,float t,const Fog &fog){
    if(!valid(m)||!i.mesh||!i.indexCount||i.indexCount%3||!std::isfinite(t)||!finite(i.model)||!finite(i.center))return false;
    DrawCall base;base.mesh=i.mesh;base.firstIndex=i.firstIndex;base.indexCount=i.indexCount;base.model=i.model;
    base.texture=m.base;base.color=m.tint;base.time=t;base.state.cull=m.doubleSided?Cull::kNone:i.mirrored?Cull::kFront:Cull::kBack;
    if(m.vertexAlpha&&m.surface!=SurfaceMode::opaque)base.alphaSource=ColorSource::kVertex;
    if(m.lighting==Lighting::vertexColor||(m.lighting==Lighting::unlit&&m.unlitVertexColor))base.rgbSource=ColorSource::kVertex;
    else if(m.lighting==Lighting::directional){
        base.rgbSource=ColorSource::kLighting;base.ambientLight=m.ambient;base.directedLight=m.directed;
        float len=std::hypot(m.direction[0],m.direction[1],m.direction[2]);
        if(!std::isfinite(len)||len<=0)return false;
        for(int k=0;k<3;++k)base.lightDirection[k]=m.direction[k]/len;
    }
    if(m.lighting==Lighting::local){
        base.rgbSource=ColorSource::kLighting;base.ambientLight=m.ambient;base.surfaceLighting=true;
        auto lights=atmosphere::selectLights(m.lights,i.center);
        base.vertexLightCount=int(lights.size());
        std::copy(lights.begin(),lights.end(),base.vertexLights.begin());
    }
    const bool fogEnabled=atmosphere::enabled(fog);
    auto applyFog=[&](DrawCall &d){
        if(fogEnabled){d.fogColor=fog.color;d.fogNear=fog.nearDistance;d.fogFar=fog.farDistance;d.fogDensity=fog.density;}
    };
    applyFog(base);
    uv(base,m,t);
    if(!finite(base.postRow0)||!finite(base.postRow1))return false;
    switch(m.surface){
        case SurfaceMode::cutout:base.state.alphaTest=AlphaTest::kCompare;base.alphaFunc=Compare::kGreaterEqual;base.alphaRef=m.cutoff;break;
        case SurfaceMode::translucent:base.state.src=Blend::kSrcAlpha;base.state.dst=Blend::kOneMinusSrcAlpha;base.state.depthWrite=false;break;
        case SurfaceMode::additive:additive(base);break;
        default:break;
    }
    switch(m.surface){
        case SurfaceMode::opaque:base.materialPass=MaterialPass::opaqueBase;break;
        case SurfaceMode::cutout:base.materialPass=MaterialPass::cutoutBase;break;
        case SurfaceMode::translucent:base.materialPass=MaterialPass::translucentBase;break;
        case SurfaceMode::additive:base.materialPass=MaterialPass::additiveBase;break;
    }
    // Fog layered opaque materials only once, after all colour layers.
    const bool localLayer=m.additiveLocalLights&&!m.lights.empty();
    const bool layered=m.lightmap||m.environment||m.emissive||localLayer;
    if(layered){base.fogFar=0;base.fogDensity=0;}
    out.push_back(base);
    auto secondary=[&](TextureId tex){
        DrawCall d;d.mesh=i.mesh;d.firstIndex=i.firstIndex;d.indexCount=i.indexCount;d.model=i.model;
        d.texture=tex;d.state.cull=base.state.cull;d.state.depthWrite=false;d.state.depthEqual=true;d.time=t;
        return d;
    };
    if(m.lightmap){
        auto d=secondary(m.lightmap);d.materialPass=MaterialPass::lightmap;d.texGen=TexGen::kUv2;d.state.src=Blend::kDstColor;d.state.dst=Blend::kZero;
        out.push_back(d);
    }
    if(localLayer){
        auto d=secondary(m.base);d.materialPass=MaterialPass::localLight;d.rgbSource=ColorSource::kLighting;d.surfaceLighting=true;
        d.color=m.tint;d.color[3]=1;d.ambientLight={0,0,0};
        auto lights=atmosphere::selectLights(m.lights,i.center);
        d.vertexLightCount=int(lights.size());std::copy(lights.begin(),lights.end(),d.vertexLights.begin());
        d.state.src=Blend::kOne;d.state.dst=Blend::kOne;uv(d,m,t);
        out.push_back(d);
    }
    if(m.environment&&m.reflection>0){
        auto d=secondary(m.environment);d.materialPass=MaterialPass::environment;d.texGen=TexGen::kEnvironment;d.color[3]=m.reflection;additive(d);
        out.push_back(d);
    }
    if(m.emissive&&m.emission>0){
        auto d=secondary(m.emissive);d.materialPass=MaterialPass::emissive;for(int k=0;k<3;++k)d.color[k]=m.emissionTint[k];d.color[3]=m.emission*(m.animatedEmission?atmosphere::intensity(m.flicker,t):1.f);additive(d);uv(d,m,t);
        out.push_back(d);
    }
    if(layered&&fogEnabled){
        auto d=secondary(0);d.materialPass=MaterialPass::fogOverlay;applyFog(d);d.fogOverlay=true;
        d.state.src=Blend::kSrcAlpha;d.state.dst=Blend::kOneMinusSrcAlpha;
        out.push_back(d);
    }
    return true;
}
std::vector<DrawCall> passes(const Material &m,const Instance &i,float t,const Fog &fog){
    std::vector<DrawCall> out;
    appendPasses(out,m,i,t,fog);
    return out;
}
Id Library::add(Material m){
    if(!valid(m)||find(m.name)||materials_.size()>=std::numeric_limits<Id>::max())return 0;
    materials_.push_back(std::move(m));return static_cast<Id>(materials_.size());
}
const Material *Library::find(Id id)const{return id&&id<=materials_.size()?&materials_[id-1]:nullptr;}
Id Library::find(const std::string &name)const{
    for(size_t i=0;i<materials_.size();++i)if(materials_[i].name==name)return static_cast<Id>(i+1);
    return 0;
}
bool Queue::add(const Material &m,const Instance &i,float t,const Fog &f,ScreenBounds bounds){
    const size_t first=draws_.size();
    // Roll back appended passes if allocation or construction throws.
    try {
        if(!appendPasses(draws_,m,i,t,f))return false;
        items_.push_back({transparent(m.surface),i.center,first,draws_.size()-first,m.surface==SurfaceMode::opaque?bounds:ScreenBounds{}});
    } catch(...) {
        draws_.resize(first);
        throw;
    }
    return true;
}
std::vector<DrawCall> Queue::ordered(const Vec3 &eye,const Vec3 &forward,ScheduleStats* schedule)const{
    if(schedule)*schedule={};
    struct Ranked {const Item* item;double depth;};
    size_t blendedCount=0;
    for(const auto& i:items_)if(i.transparent)++blendedCount;
    std::vector<DrawCall> out;
    out.reserve(draws_.size());
    std::vector<Ranked> blended;
    blended.reserve(blendedCount);
    const bool sortable=finite(eye)&&finite(forward);
    auto copyGroup=[&](const Item& i){
        out.insert(out.end(),draws_.begin()+i.first,draws_.begin()+i.first+i.count);
    };
    // Only interleave small contiguous windows of pairwise-disjoint opaque
    // groups with identical state sequences. All other groups are barriers.
    std::array<const Item*,8> batch{};size_t used=0;
    auto flush=[&](){
        if(used==1)copyGroup(*batch[0]);
        else if(used>1){
            ++schedule->batches;schedule->groupedGroups+=used;
            schedule->groupedDraws+=used*batch[0]->count;
            for(size_t pass=0;pass<batch[0]->count;++pass)
                for(size_t j=0;j<used;++j)out.push_back(draws_[batch[j]->first+pass]);
        }
        used=0;
    };
    auto eligible=[&](const Item& i){
        if(!i.bounds.valid||i.count<2)return false;
        // Require a real state alternation; no benefit from an already uniform group.
        bool different=false;
        for(size_t j=1;j<i.count;++j)if(!(draws_[i.first+j].state==draws_[i.first].state))different=true;
        return different;
    };
    auto compatible=[&](const Item& a,const Item& b){
        if(a.count!=b.count||!separated(a.bounds,b.bounds))return false;
        for(size_t j=0;j<a.count;++j)if(!(draws_[a.first+j].state==draws_[b.first+j].state))return false;
        return true;
    };
    for(const auto& i:items_){
        if(!i.transparent){
            if(!schedule){copyGroup(i);continue;}
            if(!eligible(i)){flush();copyGroup(i);continue;}
            ++schedule->eligibleGroups;
            bool fits=used<batch.size();
            for(size_t j=0;fits&&j<used;++j)fits=compatible(*batch[j],i);
            if(!fits)flush();
            batch[used++]=&i;continue;
        }
        if(schedule)flush();
        double depth=0;
        if(sortable)for(int k=0;k<3;++k)depth+=(double(i.center[k])-eye[k])*forward[k];
        blended.push_back({&i,depth});
    }
    if(schedule)flush();
    if(sortable&&blended.size()>1)
        std::stable_sort(blended.begin(),blended.end(),[](const Ranked& a,const Ranked& b){return a.depth>b.depth;});
    for(const auto& r:blended)copyGroup(*r.item);
    return out;
}
}
