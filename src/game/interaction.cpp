// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/interaction.h"
#include <cmath>
#include <algorithm>
namespace retrogiva::game {
bool interactable(EntityKind k){
    return k==EntityKind::door||k==EntityKind::elevator||k==EntityKind::keycardReader||k==EntityKind::pickup;
}
const char* interactionVerb(EntityKind k){
    switch(k){
    case EntityKind::door:return "OPEN";
    case EntityKind::elevator:return "OPERATE";
    case EntityKind::keycardReader:return "USE READER";
    case EntityKind::pickup:return "COLLECT";
    default:return "INTERACT";
    }
}
bool selectInteraction(const Registry& registry,const collision::Bvh& b,const Position& origin,
                       const Position& direction,const InteractionConfig& cfg,InteractionTarget& out){
    out={};
    if(!std::isfinite(cfg.reach)||cfg.reach<=0||cfg.reach>20||
       !std::isfinite(cfg.minAlignment)||cfg.minAlignment<0||cfg.minAlignment>1)return false;
    for(float x:origin)if(!std::isfinite(x)||std::abs(x)>1e6f)return false;
    for(float x:direction)if(!std::isfinite(x))return false;
    const double len=std::hypot(double(direction[0]),double(direction[2]));
    if(len<1e-6)return false;
    InteractionTarget best;double bestScore=0;
    for(auto id:registry.snapshot(true)){
        const auto* e=registry.get(id);
        if(!e||!interactable(e->spec.kind))continue;
        const auto& p=e->spec.transform.position;
        double dx=double(p[0])-origin[0],dy=double(p[1])-origin[1],dz=double(p[2])-origin[2];
        double distance=std::hypot(dx,dy,dz);
        if(distance>cfg.reach)continue;
        double horizontal=std::hypot(dx,dz);
        double alignment=horizontal<1e-6?1.:std::clamp((dx*direction[0]+dz*direction[2])/(horizontal*len),-1.,1.);
        if(alignment<cfg.minAlignment)continue;
        // Prefer objects near the aim axis, then distance. Stable slot order
        // breaks exact ties. Occluded candidates never win.
        double score=distance/cfg.reach+(1-alignment);
        if(best.entity&&score>=bestScore)continue;
        if(distance>1e-5){
            std::optional<collision::RayHit> hit;
            Position delta{float(dx),float(dy),float(dz)};
            // Small endpoint tolerance permits an authored point on a wall,
            // but not an object buried behind solid collision geometry.
            std::optional<size_t> ignore;
            if((e->spec.kind==EntityKind::door||e->spec.kind==EntityKind::elevator)&&e->spec.sceneNode){
                for(size_t k=0;k<cfg.sources.size();++k)if(cfg.sources[k].node==*e->spec.sceneNode){ignore=k;break;}
            }
            if(!b.raycast(origin,delta,std::max(0.,distance-.025),hit,nullptr,ignore))return false;
            if(hit)continue;
        }
        best={id,distance,alignment};bestScore=score;
    }
    out=best;return true;
}
bool requestInteraction(const Registry& r,const collision::Bvh& b,EntityId actor,
                        const Position& origin,const Position& direction,
                        const InteractionConfig& cfg,std::optional<InteractionEvent>& out){
    out.reset();const auto* a=r.get(actor);
    if(!a||!a->spec.enabled||a->spec.kind!=EntityKind::player)return false;
    InteractionTarget target;
    if(!selectInteraction(r,b,origin,direction,cfg,target))return false;
    if(target.entity)out=InteractionEvent{actor,target.entity,r.get(target.entity)->spec.kind};
    return true;
}
}
