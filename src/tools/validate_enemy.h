// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "viewer/enemy.h"
#include "game/combat.h"
#include "game/doors.h"
#include <iostream>
namespace retrogiva::tools {
inline bool validateEnemy(const assets::StaticScene& scene,const std::filesystem::path& rig,std::string& error){
    using namespace viewer;
    using namespace game;
    EnemyAsset a;std::unique_ptr<EntityScene> entities;
    if(!loadEnemy(rig,a,error)||!importEntities(scene,entities,error))return false;
    auto& r=entities->registry;Health hp;Combat combat;Doors doors;collision::Bvh tree;
    if(!hp.initialize(r)||!combat.initialize(*entities,error)||!doors.initialize(scene,*entities,tree,error))return false;
    auto fail=[&](const char* s){error=s;return false;};
    auto ids=r.snapshot(EntityKind::enemy);if(ids.size()!=5)return fail("Enemy count");
    for(auto id:ids){auto* b=entities->binding(id);if(!b||b->visible||b->resource!="automaton")return fail("Enemy binding");}
    EnemyMotion first,second;
    if(!first.reset(a,0,error)||!second.reset(a,.4,error))return false;
    auto near=r.find("target_near"),actor=r.find("spawn");
    if(!first.update(false,false,true,.1,error)||first.state()!=EnemyMotionState::walk||
       !first.update(false,false,false,.1,error)||first.state()!=EnemyMotionState::idle)return fail("Walk/idle");
    for(int i=0;i<4;++i){
        CombatEvent event;
        if(!combat.resolve(r,hp,{actor,uint64_t(i+1),{{0,1.6f,5},{0,0,-1}}},event,tree)||event.hit.target!=near)return fail("Enemy shot");
        if(!first.update(hp.find(r,near)->dead(),true,false,.1,error))return false;
        if(first.state()!=(i==3?EnemyMotionState::death:EnemyMotionState::hit))return fail("Enemy reaction");
        if(!second.update(false,false,false,.1,error)||second.state()!=EnemyMotionState::idle)return fail("Independent state");
    }
    for(int i=0;i<120;++i){
        if(!first.update(true,false,false,1./60,error))return false;
        assets::EvaluatedPose pose;
        if(!assets::evaluatePose(a.avatar.rig,first.animation().pose(),pose,error))return false;
        for(size_t k=0;k<a.avatar.rig.nodes.size();++k)if(a.avatar.rig.nodes[k].skin>=0){
            assets::JointPalette p;if(!assets::buildJointPalette(a.avatar.rig,pose,k,p,error)||!reluva::gfx::validSkinPalette(p.matrices,p.matrices.size()))return fail("Enemy palette");
        }
    }
    if(first.state()!=EnemyMotionState::death||first.animation().playback().time<a.avatar.rig.clips[a.death].duration-1e-6)return fail("Death hold");
    EnemyMotion restored;
    if(!restored.restoreDefeated(a,error)||restored.state()!=EnemyMotionState::death||
       restored.animation().transitioning()||restored.animation().playback().time!=a.avatar.rig.clips[a.death].duration||
       !restored.update(true,false,false,.1,error)||restored.animation().playback().time!=a.avatar.rig.clips[a.death].duration)
        return fail("Restored death pose");
    hp.reset(r);combat.reset();
    if(!first.reset(a,0,error)||hp.find(r,near)->current!=100||first.state()!=EnemyMotionState::idle)return fail("Enemy reset");
    std::cout<<"ENEMY PASS instances=5 clips="<<a.avatar.rig.clips.size()<<" independent=1 death=1 reset=1\n";return true;
}
}
