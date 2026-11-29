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
       !finite(m.uvScale)||!finite(m.uvOffset)||!finite(m.uvScroll)||
       !std::isfinite(m.uvRotation)||!std::isfinite(m.uvSpin)||!unit(m.cutoff)||!unit(m.reflection)||!unit(m.emission)||
       !std::all_of(m.tint.begin(),m.tint.end(),unit)||m.uvScale[0]==0||m.uvScale[1]==0)return false;
    switch(m.lighting){case Lighting::unlit:case Lighting::vertexColor:break;case Lighting::directional:
        if(m.direction[0]==0&&m.direction[1]==0&&m.direction[2]==0)return false;break;default:return false;}
    switch(m.surface){case SurfaceMode::opaque:case SurfaceMode::cutout:case SurfaceMode::translucent:case SurfaceMode::additive:break;default:return false;}
    // Secondary passes require an opaque, depth-writing base. Cutouts need
    // matching masks on every pass; translucent multipass is not supported.
    if(m.surface!=SurfaceMode::opaque&&(m.lightmap||m.environment||m.emissive))return false;
    return true;
}
std::vector<DrawCall> passes(const Material &m,const Instance &i,float t,const Fog &fog){
    if(!valid(m)||!i.mesh||!i.indexCount||i.indexCount%3||!std::isfinite(t)||!finite(i.model)||!finite(i.center))return {};
    DrawCall base;base.mesh=i.mesh;base.firstIndex=i.firstIndex;base.indexCount=i.indexCount;base.model=i.model;
    base.texture=m.base;base.color=m.tint;base.time=t;base.state.cull=m.doubleSided?Cull::kNone:Cull::kBack;
    if(m.lighting==Lighting::vertexColor)base.rgbSource=ColorSource::kVertex;
    else if(m.lighting==Lighting::directional){
        base.rgbSource=ColorSource::kLighting;base.ambientLight=m.ambient;base.directedLight=m.directed;
        float len=std::hypot(m.direction[0],m.direction[1],m.direction[2]);
        if(!std::isfinite(len)||len<=0)return {};
        for(int k=0;k<3;++k)base.lightDirection[k]=m.direction[k]/len;
    }
    if(finite(fog.color)&&std::isfinite(fog.nearDistance)&&std::isfinite(fog.farDistance)&&
       fog.nearDistance>=0&&fog.farDistance>fog.nearDistance){
        base.fogColor=fog.color;base.fogNear=fog.nearDistance;base.fogFar=fog.farDistance;
    }
    uv(base,m,t);
    if(!finite(base.postRow0)||!finite(base.postRow1))return {};
    switch(m.surface){
        case SurfaceMode::cutout:base.state.alphaTest=AlphaTest::kCompare;base.alphaFunc=Compare::kGreaterEqual;base.alphaRef=m.cutoff;break;
        case SurfaceMode::translucent:base.state.src=Blend::kSrcAlpha;base.state.dst=Blend::kOneMinusSrcAlpha;base.state.depthWrite=false;break;
        case SurfaceMode::additive:additive(base);break;
        default:break;
    }
    // Multipass lightmap multiplies the already drawn base; a separate
    // fog pass is needed for correct fogged lightmaps. Until M2.5, disable
    // fog on lightmapped materials instead of multiplying fog by the map.
    if(m.lightmap)base.fogFar=0;
    std::vector<DrawCall> out{base};
    auto secondary=[&](TextureId tex){
        DrawCall d;d.mesh=i.mesh;d.firstIndex=i.firstIndex;d.indexCount=i.indexCount;d.model=i.model;
        d.texture=tex;d.state.cull=base.state.cull;d.state.depthWrite=false;d.state.depthEqual=true;d.time=t;
        return d;
    };
    if(m.lightmap){
        auto d=secondary(m.lightmap);d.texGen=TexGen::kUv2;d.state.src=Blend::kDstColor;d.state.dst=Blend::kZero;
        out.push_back(d);
    }
    if(m.environment&&m.reflection>0){
        auto d=secondary(m.environment);d.texGen=TexGen::kEnvironment;d.color[3]=m.reflection;additive(d);
        d.fogNear=base.fogNear;d.fogFar=base.fogFar;out.push_back(d);
    }
    if(m.emissive&&m.emission>0){
        auto d=secondary(m.emissive);d.color[3]=m.emission;additive(d);uv(d,m,t);
        d.fogNear=base.fogNear;d.fogFar=base.fogFar;out.push_back(d);
    }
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
bool Queue::add(const Material &m,const Instance &i,float t,const Fog &f){
    auto d=passes(m,i,t,f);if(d.empty())return false;
    items_.push_back({transparent(m.surface),i.center,std::move(d)});return true;
}
std::vector<DrawCall> Queue::ordered(const Vec3 &eye,const Vec3 &forward)const{
    std::vector<const Item*> opaque,blended;
    for(const auto &i:items_)(i.transparent?blended:opaque).push_back(&i);
    auto depth=[&](const Item *i){
        double d=0;for(int k=0;k<3;++k)d+=(double(i->center[k])-eye[k])*forward[k];return d;
    };
    if(finite(eye)&&finite(forward))std::stable_sort(blended.begin(),blended.end(),[&](auto a,auto b){return depth(a)>depth(b);});
    std::vector<DrawCall> out;
    for(auto list:{&opaque,&blended})for(auto i:*list)out.insert(out.end(),i->draws.begin(),i->draws.end());
    return out;
}
}
