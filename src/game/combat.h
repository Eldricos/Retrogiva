// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/weapon.h"
#include "game/entity_scene.h"
#include "collision/bvh.h"
namespace retrogiva::game {
enum class HitKind { miss, world, target };
struct CombatHit {HitKind kind=HitKind::miss;EntityId target;size_t source=0;double distance=0;Position point{};};
struct CombatEvent {ShotEvent shot;CombatHit hit;HealthEvent health;};
// Mechanical target proxy: fixed world-axis box relative to entity origin.
// Authored enemy spawns use feet origin; no movement collider yet.
class Combat {
public:
    bool initialize(const EntityScene&,std::string&);
    bool trace(const Registry&,const Health&,EntityId,const AimRay&,CombatHit&,const collision::Bvh&)const;
    // Resolve once per accepted shot sequence. Reset sequence with weapon reset.
    bool resolve(const Registry&,Health&,const ShotEvent&,CombatEvent&,const collision::Bvh&);
    void reset(){last_.clear();}
    void applyVisibility(const EntityScene&,const Health&,std::vector<uint8_t>&,size_t&)const;
    size_t count()const{return targets_.size();}
private:
    struct Target {EntityId id;std::optional<size_t> visual;};
    const Registry* owner_=nullptr;
    std::vector<Target> targets_;
    std::map<uint32_t,std::pair<EntityId,uint64_t>> last_;
};
const char* hitName(HitKind);
}
