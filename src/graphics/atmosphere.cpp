// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/atmosphere.h"
#include <algorithm>
#include <cmath>
namespace retrogiva::atmosphere {
namespace {
bool unit(float v){return std::isfinite(v)&&v>=0&&v<=1;}
bool finite(const Vec3& v){return std::all_of(v.begin(),v.end(),[](float f){return std::isfinite(f);});}
bool color(const Vec3& v){return std::all_of(v.begin(),v.end(),unit);}
uint32_t hash(uint32_t n){n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;return n^(n>>16);}
}
bool valid(const Fog &f){
    return color(f.color)&&std::isfinite(f.nearDistance)&&std::isfinite(f.farDistance)&&std::isfinite(f.density)&&
        f.nearDistance>=0&&f.density>=0&&(f.farDistance==0||f.farDistance>f.nearDistance);
}
bool enabled(const Fog &f){return valid(f)&&(f.density>0||f.farDistance>f.nearDistance);}
float amount(const Fog &f,float distance){
    if(!enabled(f)||!std::isfinite(distance))return 0;
    float d=std::max(0.f,distance-f.nearDistance);
    return f.density>0?-std::expm1(-f.density*d):std::clamp(d/std::max(.001f,f.farDistance-f.nearDistance),0.f,1.f);
}
bool valid(const Light &l){return finite(l.position)&&color(l.color)&&std::isfinite(l.radius)&&l.radius>0&&unit(l.intensity);}
std::vector<VertexLight> selectLights(const std::vector<Light>& lights,const Vec3 &center){
    struct Candidate{VertexLight light;double score;};
    std::vector<Candidate> c;
    if(!finite(center))return {};
    for(auto &l:lights)if(valid(l)&&l.intensity>0){
        double d=std::hypot(double(l.position[0])-center[0],double(l.position[1])-center[1],double(l.position[2])-center[2]);
        // Keep lights even outside the center's radius: large meshes can
        // intersect lights near their edges. Rank by intensity and distance.
        double score=l.intensity*std::max({l.color[0],l.color[1],l.color[2]})/(1+d/l.radius);
        VertexLight v;v.position=l.position;v.radius=l.radius;
        for(int k=0;k<3;++k)v.color[k]=l.color[k]*l.intensity;
        if(score>0)c.push_back({v,score});
    }
    std::stable_sort(c.begin(),c.end(),[](const auto&a,const auto&b){return a.score>b.score;});
    std::vector<VertexLight> out;
    for(size_t k=0;k<c.size()&&k<size_t(kMaxVertexLights);++k)out.push_back(c[k].light);
    return out;
}
bool valid(const Flicker &f){return unit(f.low)&&unit(f.high)&&f.low<=f.high&&std::isfinite(f.frequency)&&f.frequency>=0;}
float intensity(const Flicker &f,float seconds){
    if(!valid(f)||!std::isfinite(seconds))return 0;
    double phase=std::max(0.0,double(seconds))*f.frequency;
    uint32_t tick=uint32_t(std::fmod(std::floor(phase),4294967296.0));
    float u=float(phase-std::floor(phase));u=u*u*(3-2*u);
    auto sample=[&](uint32_t n){return float(hash(n^f.seed)&65535u)/65535.f;};
    return f.low+(f.high-f.low)*(sample(tick)*(1-u)+sample(tick+1u)*u);
}
bool valid(const Steam &s){return finite(s.origin)&&color(s.color)&&std::isfinite(s.radius)&&s.radius>0&&unit(s.opacity);}
DynamicLight volume(const Steam &s){
    DynamicLight d;if(!valid(s))return d;
    d.origin=s.origin;d.radius=s.radius;d.fog=s.opacity;
    for(int k=0;k<3;++k)d.color[k]=s.color[k]*s.opacity;
    return d;
}
}
