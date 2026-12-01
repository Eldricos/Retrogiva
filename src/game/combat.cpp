// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/combat.h"
#include <algorithm>
#include <cmath>
namespace retrogiva::game {
namespace {
constexpr double range=24;
constexpr int damage=25;
bool boxHit(const AimRay& ray,const Position& feet,double& distance){
    const double lo[3]={feet[0]-.45,feet[1],feet[2]-.45};
    const double hi[3]={feet[0]+.45,feet[1]+1.8,feet[2]+.45};
    double near=0,far=range;
    for(int j=0;j<3;++j){
        double p=ray.origin[j],d=ray.direction[j];
        if(std::abs(d)<1e-12){if(p<lo[j]||p>hi[j])return false;continue;}
        double a=(lo[j]-p)/d,b=(hi[j]-p)/d;
        if(a>b)std::swap(a,b);
        near=std::max(near,a);far=std::min(far,b);
        if(near>far)return false;
    }
    distance=near;return true;
}
}
const char* hitName(HitKind k){return k==HitKind::target?"TARGET":k==HitKind::world?"WORLD":"MISS";}
bool Combat::initialize(const EntityScene& scene,std::string& error){
    error.clear();Combat next;next.owner_=&scene.registry;
    for(auto id:scene.registry.snapshot(EntityKind::enemy)){
        auto* e=scene.registry.get(id);const auto* b=scene.binding(id);
        if(!e||!b){error="Missing target binding";return false;}
        next.targets_.push_back({id,b->visible?std::optional<size_t>(b->node):std::nullopt});
    }
    *this=std::move(next);return true;
}
bool Combat::trace(const Registry& r,const Health& health,EntityId actor,const AimRay& input,CombatHit& out,const collision::Bvh& tree)const{
    if(owner_!=&r||!health.canAct(r,actor))return false;
    AimRay ray;if(!makeAimRay(input.origin,input.direction,ray))return false;
    CombatHit hit;hit.distance=range;
    std::optional<collision::RayHit> wall;
    if(!tree.raycast(ray.origin,ray.direction,range,wall))return false;
    if(wall){hit.kind=HitKind::world;hit.distance=wall->distance;hit.source=wall->source;}
    for(const auto& t:targets_){
        if(t.id==actor||!health.canAct(r,t.id))continue;
        const auto* e=r.get(t.id);double distance;
        if(boxHit(ray,e->spec.transform.position,distance)&&
           (distance<hit.distance-1e-5||(hit.kind==HitKind::miss&&distance<=hit.distance))){
            hit.kind=HitKind::target;hit.target=t.id;hit.distance=distance;hit.source=0;
        }
    }
    for(int j=0;j<3;++j)hit.point[j]=ray.origin[j]+float(ray.direction[j]*hit.distance);
    out=hit;return true;
}
bool Combat::resolve(const Registry& r,Health& health,const ShotEvent& shot,CombatEvent& out,const collision::Bvh& tree){
    if(!shot.sequence||owner_!=&r)return false;
    auto it=last_.find(shot.actor.slot);
    if(it!=last_.end()&&it->second.first==shot.actor&&shot.sequence<=it->second.second)return false;
    CombatEvent event;event.shot=shot;
    if(!trace(r,health,shot.actor,shot.aim,event.hit,tree))return false;
    if(event.hit.kind==HitKind::target){
        event.health=health.damage(r,{event.hit.target,shot.actor,damage,DamageKind::combat});
        if(event.health.result!=HealthResult::damaged&&event.health.result!=HealthResult::killed)return false;
    }
    last_[shot.actor.slot]={shot.actor,shot.sequence};out=event;return true;
}
void Combat::applyVisibility(const EntityScene& scene,const Health& health,std::vector<uint8_t>& mask,size_t& count)const{
    if(owner_!=&scene.registry)return;
    for(const auto& t:targets_){
        auto* state=health.find(scene.registry,t.id);auto* e=scene.registry.get(t.id);
        if(t.visual&&*t.visual<mask.size()&&mask[*t.visual]&&(!state||!e||!e->spec.enabled||state->dead())){
            mask[*t.visual]=0;if(count)--count;
        }
    }
}
}
