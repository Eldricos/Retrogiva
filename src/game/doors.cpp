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
        if(!e||(e->spec.kind!=EntityKind::door&&e->spec.kind!=EntityKind::elevator))continue;
        auto i=std::find_if(next.base_.sources.begin(),next.base_.sources.end(),[&](const auto& s){return s.node==b.node;});
        if(i==next.base_.sources.end()){error="Missing door collider";return false;}
        double height=double(i->bounds.maximum[1])-i->bounds.minimum[1];
        if(!std::isfinite(height)||height<.1||height>10){error="Invalid door height";return false;}
        DoorState door;door.entity=b.entity;door.node=b.node;door.source=size_t(i-next.base_.sources.begin());
        door.elevator=e->spec.kind==EntityKind::elevator;
        door.travel={0,door.elevator?2.f:float(height+.15),0};door.locked=door.initiallyLocked=!b.key.empty();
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
       (target->spec.kind!=EntityKind::door&&target->spec.kind!=EntityKind::elevator)||e.kind!=target->spec.kind)return DoorResult::ignored;
    for(auto& d:states_)if(d.entity==e.target){
        if(d.locked)return DoorResult::locked;
        d.openRequested=!d.openRequested;d.blocked=false;
        return d.elevator?(d.openRequested?DoorResult::ascending:DoorResult::descending):(d.openRequested?DoorResult::opening:DoorResult::closing);
    }
    return DoorResult::ignored;
}
DoorResult Doors::signal(EntityId id,assets::TriggerAction action,const Registry& registry){
    const auto* e=registry.get(id);
    if(!e||!e->spec.enabled||(e->spec.kind!=EntityKind::door&&e->spec.kind!=EntityKind::elevator))return DoorResult::ignored;
    for(auto& d:states_)if(d.entity==id){
        if(d.locked)return DoorResult::locked;
        switch(action){
        case assets::TriggerAction::open:d.openRequested=true;break;
        case assets::TriggerAction::close:d.openRequested=false;break;
        case assets::TriggerAction::toggle:d.openRequested=!d.openRequested;break;
        default:return DoorResult::ignored;
        }
        d.blocked=false;
        return d.elevator?(d.openRequested?DoorResult::ascending:DoorResult::descending):(d.openRequested?DoorResult::opening:DoorResult::closing);
    }
    return DoorResult::ignored;
}
bool Doors::unlockAndOpen(EntityId id,const Registry& registry){
    const auto* e=registry.get(id);
    if(!e||!e->spec.enabled||e->spec.kind!=EntityKind::door)return false;
    for(auto& d:states_)if(d.entity==id&&!d.elevator){
        d.locked=false;d.openRequested=true;d.blocked=false;return true;
    }
    return false;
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
    return advanceImpl(dt,p,nullptr,tree,error);
}
bool Doors::advance(double dt,const collision::Capsule& p,collision::Bvh& tree,std::string& error,std::span<const collision::Capsule> enemies){
    return advanceImpl(dt,p,nullptr,tree,error,enemies);
}
bool Doors::advanceWithPlayer(double dt,collision::CharacterController& player,collision::Bvh& tree,std::string& error,std::span<const collision::Capsule> enemies){
    return advanceImpl(dt,collision::body(player.config(),player.state()),&player,tree,error,enemies);
}
bool Doors::advanceImpl(double dt,const collision::Capsule& initial,collision::CharacterController* player,collision::Bvh& tree,std::string& error,std::span<const collision::Capsule> enemies){
    auto p=initial;
    error.clear();
    if(!std::isfinite(dt)||dt<0||dt>.25||!finite(p.a)||!finite(p.b)||!std::isfinite(p.radius)||p.radius<=0||p.radius>10){
        error="Invalid door step";return false;
    }
    for(const auto& c:enemies)if(!finite(c.a)||!finite(c.b)||!std::isfinite(c.radius)||c.radius<=0||c.radius>10){error="Invalid enemy capsule";return false;}
    auto next=states_;bool moved=false;float carry=0;
    // At most one platform supports a player. Support is a downward ray
    // against the actual current triangles, not merely the platform AABB.
    std::optional<size_t> support;
    if(player&&player->state().grounded){
        std::optional<collision::RayHit> hit;
        auto foot=player->state().feet;foot[1]+=.015f;
        if(!tree.raycast(foot,{0,-1,0},.06,hit)){error="Support query failed";return false;}
        if(hit&&hit->normal[1]>=player->config().groundNormalY) support=hit->source;
    }
    // Move doors first and lifts second; for each carrying lift, test
    // passenger translation against the current proposed positions of all
    // other colliders, excluding only the supporting lift itself.
    for(auto& s:next){s.blocked=false;s.carrying=false;}
    for(int pass=0;pass<2;++pass)for(auto& s:next){
        if(s.elevator!=(pass==1))continue;
        double goal=s.openRequested?1:0,rate=s.elevator?.5:1.;
        double fraction=s.fraction+std::clamp(goal-s.fraction,-dt*rate,dt*rate);
        const bool rider=s.elevator&&support&&*support==s.source;
        s.carrying=rider;
        if(fraction==s.fraction)continue;
        const float dy=float(s.travel[1]*fraction)-float(s.travel[1]*s.fraction);
        if(!s.elevator&&dy<0&&std::any_of(enemies.begin(),enemies.end(),[&](const auto& c){return intersectsSwept(base_.sources[s.source].bounds,s,fraction,c);})){s.blocked=true;continue;}
        if(rider){
            // Rebuild a temporary clearance tree from original triangles and
            // proposed offsets. Keep source IDs stable; omit only support.
            auto clearance=base_;
            for(const auto& other:next){
                const auto& source=clearance.sources[other.source];
                for(size_t k=source.firstTriangle;k<source.firstTriangle+source.triangleCount;++k)
                    for(auto& vertex:clearance.triangles[k].vertices)vertex[1]+=float(other.travel[1]*other.fraction);
            }
            std::erase_if(clearance.triangles,[&](const auto& t){return t.source==s.source;});
            collision::Bvh obstacles;if(!obstacles.build(clearance,error))return false;
            std::optional<collision::SweepHit> hit;
            if(!collision::sweep(obstacles,p,{0,dy,0},hit)){error="Passenger clearance query failed";return false;}
            if(hit){s.blocked=true;continue;}
            carry=dy;p.a[1]+=dy;p.b[1]+=dy;
        }else if(intersectsSwept(base_.sources[s.source].bounds,s,fraction,p)){
            if(s.elevator||dy<=0){s.blocked=true;continue;}
            // Opening door: relative capsule sweep against only this door at
            // its current pose. Side tangent contact is not a blocking hit.
            collision::CollisionWorld leaf;leaf.sources.resize(1);
            const auto& source=base_.sources[s.source];
            for(size_t k=source.firstTriangle;k<source.firstTriangle+source.triangleCount;++k){
                auto t=base_.triangles[k];t.source=0;
                for(auto& vertex:t.vertices)vertex[1]+=float(s.travel[1]*s.fraction);
                leaf.triangles.push_back(t);
            }
            collision::Bvh doorTree;if(!doorTree.build(leaf,error))return false;
            std::optional<collision::SweepHit> hit;
            if(!collision::sweep(doorTree,p,{0,-dy,0},hit)){error="Door opening clearance query failed";return false;}
            if(hit){s.blocked=true;continue;}
        }
        s.fraction=fraction;moved=true;
    }
    // Stage player and tree before committing either. Preserve fixed-tick
    // remainder, velocity and grounded flag during the support translation.
    auto staged=player?*player:collision::CharacterController{};
    if(carry!=0&&!staged.translateSupport(carry)){error="Passenger translation failed";return false;}
    if(moved){if(!rebuild(next,tree,offsets_,error))return false;++rebuildCount_;}
    if(player&&carry!=0)*player=staged;
    states_=std::move(next);return true;
}
bool Doors::restore(const std::vector<DoorState>& states,collision::Bvh& tree,std::string& error){
    if(states.size()!=states_.size()){error="Mechanism count mismatch";return false;}
    auto next=states_;
    for(size_t i=0;i<states.size();++i){
        const auto& s=states[i];auto& d=next[i];
        if(s.entity!=d.entity||!std::isfinite(s.fraction)||s.fraction<0||s.fraction>1||(s.locked&&(!d.initiallyLocked||s.openRequested||s.fraction!=0))){error="Invalid mechanism state";return false;}
        d.fraction=s.fraction;d.openRequested=s.openRequested;d.locked=s.locked;d.blocked=d.carrying=false;
    }
    if(!rebuild(next,tree,offsets_,error))return false;
    states_=std::move(next);++rebuildCount_;return true;
}
bool Doors::reset(collision::Bvh& tree,std::string& error){
    auto next=states_;for(auto& d:next){d.fraction=0;d.openRequested=false;d.blocked=false;d.carrying=false;d.locked=d.initiallyLocked;}
    if(!rebuild(next,tree,offsets_,error))return false;
    states_=std::move(next);rebuildCount_=0;return true;
}
}
