// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/doors.h"
#include <algorithm>
#include <cmath>
namespace retrogiva::game {
namespace {
bool finite(const Position& p){for(float v:p)if(!std::isfinite(v)||std::abs(v)>1e6f)return false;return true;}
bool intersectsSwept(const collision::Bounds& box,const DoorState& d,double next,const collision::Capsule& p){
    // Conservative swept AABB against capsule AABB. Prevent both opening
    // and closing into the player; may pause near corners rather than crush.
    for(int i=0;i<3;++i){
        double a=d.travel[i]*d.fraction,b=d.travel[i]*next;
        double lo=box.minimum[i]+std::min(a,b),hi=box.maximum[i]+std::max(a,b);
        double pl=std::min(p.a[i],p.b[i])-p.radius-.002,ph=std::max(p.a[i],p.b[i])+p.radius+.002;
        if(hi<pl||lo>ph)return false;
    }
    return true;
}
}
bool Doors::initialize(const assets::StaticScene& scene,const EntityScene& entities,collision::Bvh& tree,std::string& error){
    Doors next;
    if(!collision::build(scene,next.base_,error,true))return false;
    next.offsets_.resize(scene.nodes.size());
    for(const auto& b:entities.bindings){
        auto* e=entities.registry.get(b.entity);
        if(!e||e->spec.kind!=EntityKind::door)continue;
        auto i=std::find_if(next.base_.sources.begin(),next.base_.sources.end(),[&](const auto& s){return s.node==b.node;});
        if(i==next.base_.sources.end()){error="Missing door collider";return false;}
        double height=double(i->bounds.maximum[1])-i->bounds.minimum[1];
        if(!std::isfinite(height)||height<.1||height>10){error="Invalid door height";return false;}
        DoorState door;door.entity=b.entity;door.node=b.node;door.source=size_t(i-next.base_.sources.begin());
        door.travel={0,float(height+.15),0};door.locked=!b.key.empty();
        next.states_.push_back(door);
    }
    collision::Bvh fresh;
    if(!fresh.build(next.base_,error))return false;
    *this=std::move(next);tree=std::move(fresh);return true;
}
const DoorState* Doors::find(EntityId id)const{
    for(const auto& d:states_)if(d.entity==id)return &d;
    return nullptr;
}
DoorResult Doors::request(const InteractionEvent& e,const Registry& registry){
    auto* actor=registry.get(e.actor);auto* target=registry.get(e.target);
    if(!actor||!actor->spec.enabled||actor->spec.kind!=EntityKind::player||!target||!target->spec.enabled||
       target->spec.kind!=EntityKind::door||e.kind!=EntityKind::door)return DoorResult::ignored;
    for(auto& d:states_)if(d.entity==e.target){
        if(d.locked)return DoorResult::locked;
        d.openRequested=!d.openRequested;d.blocked=false;
        return d.openRequested?DoorResult::opening:DoorResult::closing;
    }
    return DoorResult::ignored;
}
bool Doors::rebuild(const std::vector<DoorState>& states,collision::Bvh& tree,std::vector<Position>& offsets,std::string& error)const{
    auto world=base_;std::vector<Position> positions(offsets_.size());
    for(const auto& d:states){
        Position shift{};for(int i=0;i<3;++i)shift[i]=float(d.travel[i]*d.fraction);
        positions[d.node]=shift;
        const auto& s=world.sources[d.source];
        for(size_t k=s.firstTriangle;k<s.firstTriangle+s.triangleCount;++k)
            for(auto& p:world.triangles[k].vertices)for(int j=0;j<3;++j)p[j]+=shift[j];
    }
    // Bvh recomputes triangle bounds/normals; source order unchanged.
    collision::Bvh fresh;if(!fresh.build(world,error))return false;
    tree=std::move(fresh);offsets=std::move(positions);return true;
}
bool Doors::advance(double dt,const collision::Capsule& p,collision::Bvh& tree,std::string& error){
    error.clear();
    if(!std::isfinite(dt)||dt<0||dt>.25||!finite(p.a)||!finite(p.b)||!std::isfinite(p.radius)||p.radius<=0||p.radius>10){
        error="Invalid door step";return false;
    }
    auto next=states_;bool moved=false;
    for(auto& d:next){
        double goal=d.openRequested?1:0;
        double fraction=d.fraction+std::clamp(goal-d.fraction,-dt,dt);
        d.blocked=false;
        if(fraction==d.fraction)continue;
        if(intersectsSwept(base_.sources[d.source].bounds,d,fraction,p)){
            d.blocked=true;continue;
        }
        d.fraction=fraction;moved=true;
    }
    if(moved&&!rebuild(next,tree,offsets_,error))return false;
    states_=std::move(next);return true;
}
bool Doors::reset(collision::Bvh& tree,std::string& error){
    auto next=states_;for(auto& d:next){d.fraction=0;d.openRequested=false;d.blocked=false;}
    if(!rebuild(next,tree,offsets_,error))return false;
    states_=std::move(next);return true;
}
}
