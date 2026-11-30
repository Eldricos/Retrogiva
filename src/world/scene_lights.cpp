// SPDX-License-Identifier: GPL-3.0-or-later
#include "world/scene_lights.h"
#include <algorithm>
#include <cmath>
namespace retrogiva::world {
std::vector<SceneLight> sceneLights(const assets::StaticScene &s,const IndoorWorld &w){
    std::vector<SceneLight> out;
    for(auto k:s.objects){
        if(k>=s.nodes.size())continue;
        const auto &n=s.nodes[k];if(!n.active||n.metadata.kind!=assets::ObjectKind::point_light)continue;
        SceneLight l;l.node=k;l.name=n.metadata.id;l.properties=n.metadata.light;
        l.room=k<w.nodeRooms.size()?w.nodeRooms[k]:noRoom;
        l.value={{n.world[12],n.world[13],n.world[14]},l.properties.color,l.properties.radius,l.properties.intensity};
        l.seed=2166136261u;for(unsigned char c:l.name){l.seed^=c;l.seed*=16777619u;}
        if(atmosphere::valid(l.value))out.push_back(std::move(l));
    }
    return out;
}
float lightFactor(const SceneLight &l,float seconds){
    const auto &p=l.properties;
    if(!std::isfinite(seconds))return 0;
    switch(p.motion){
        case assets::LightMotion::steady:return 1;
        case assets::LightMotion::flicker:return atmosphere::intensity({p.low,1,p.frequency,l.seed},seconds);
        case assets::LightMotion::pulse:{
            double phase=std::fmod(std::max(0.,double(seconds))*p.frequency,1.);
            return p.low+(1-p.low)*float(.5-.5*std::cos(6.283185307179586*phase));
        }
    }return 0;
}
std::vector<atmosphere::Light> lightsFor(std::span<const SceneLight> lights,RoomId room,const reluva::gfx::Vec3 &lo,const reluva::gfx::Vec3 &hi,float seconds){
    struct Candidate{atmosphere::Light light;double score;};
    std::vector<Candidate> best;
    for(int i=0;i<3;++i)if(!std::isfinite(lo[i])||!std::isfinite(hi[i])||lo[i]>hi[i])return {};
    for(const auto &s:lights){
        if(room&&s.room&&room!=s.room)continue;
        auto l=s.value;l.intensity*=lightFactor(s,seconds);
        if(!atmosphere::valid(l)||l.intensity<=0)continue;
        double d2=0;
        for(int i=0;i<3;++i){double d=double(l.position[i])-std::clamp(l.position[i],lo[i],hi[i]);d2+=d*d;}
        double d=std::sqrt(d2);if(d>=l.radius)continue;
        double score=l.intensity*std::max({l.color[0],l.color[1],l.color[2]})*(1-d/l.radius);
        if(score<=0)continue;
        auto it=std::find_if(best.begin(),best.end(),[&](const auto &x){return score>x.score;});
        best.insert(it,{l,score});if(best.size()>size_t(reluva::gfx::kMaxVertexLights))best.pop_back();
    }
    std::vector<atmosphere::Light> out;for(const auto &c:best)out.push_back(c.light);return out;
}
}
