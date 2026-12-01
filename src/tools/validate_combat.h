// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/combat.h"
#include "game/doors.h"
#include <iostream>
namespace retrogiva::tools {
inline bool validateCombat(const assets::StaticScene& scene,std::string& error){
    using namespace game;
    std::unique_ptr<EntityScene> entities;
    if(!importEntities(scene,entities,error))return false;
    auto& r=entities->registry;auto actor=r.find("spawn");
    Health hp;Combat combat;Doors doors;collision::Bvh tree;
    if(!hp.initialize(r)||!combat.initialize(*entities,error)||!doors.initialize(scene,*entities,tree,error))return false;
    auto fail=[&](const char* s){error=s;return false;};
    if(combat.count()!=5)return fail("Target count");
    auto near=r.find("target_near"),far=r.find("target_far");
    if(!hp.find(r,near)||!hp.find(r,far))return fail("Target health");
    uint64_t seq=0;CombatEvent event;
    auto fire=[&](Position origin,Position direction){return combat.resolve(r,hp,{actor,++seq,{origin,direction}},event,tree);};
    for(int i=0;i<4;++i){
        if(!fire({0,1.6f,5},{0,0,-1})||event.hit.target!=near||event.health.after!=75-i*25)return fail("Nearest target damage");
    }
    if(event.health.result!=HealthResult::killed||!fire({0,1.6f,5},{0,0,-1})||event.hit.target!=far)return fail("Dead target exclusion");
    if(!fire({3,1.6f,5},{0,0,-1})||event.hit.kind!=HitKind::world)return fail("Cover occlusion");
    if(!fire({6,1.6f,5},{0,0,-1})||event.hit.kind!=HitKind::world)return fail("Closed gate occlusion");
    if(doors.signal(r.find("gate"),assets::TriggerAction::open,r)!=DoorResult::opening)return fail("Gate request");
    collision::Capsule player{{0,.3f,5},{0,1.5f,5},.3};
    for(int i=0;i<4;++i)if(!doors.advance(.25,player,tree,error))return false;
    if(!fire({6,1.6f,5},{0,0,-1})||event.hit.target!=r.find("target_gate"))return fail("Open gate shot");
    if(combat.resolve(r,hp,event.shot,event,tree))return fail("Duplicate shot");
    hp.reset(r);combat.reset();
    if(hp.find(r,near)->current!=100||!doors.reset(tree,error))return fail("Reset");
    std::cout<<"COMBAT PASS targets=5 damage=25 occlusion=1 reset=1\n";return true;
}
}
