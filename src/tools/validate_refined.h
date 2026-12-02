// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/enemy_brain.h"
#include "game/doors.h"
#include "viewer/enemy.h"
#include <iostream>
#include <cmath>
namespace retrogiva::tools {
inline bool validateRefined(const assets::StaticScene& scene,const std::filesystem::path& rig,std::string& error){
    using namespace game;using namespace navigation;using namespace viewer;
    auto fail=[&](const char* s){error=s;return false;};
    EnemyAsset asset;NavMesh nav;std::unique_ptr<EntityScene> entities;Doors doors;collision::Bvh tree;
    if(!loadEnemy(rig,asset,error)||!asset.attack||!nav.build(scene,error)||!importEntities(scene,entities,error)||!doors.initialize(scene,*entities,tree,error))return false;
    std::cout<<"REFINED_ATTACK_DURATION seconds="<<asset.avatar.rig.clips[*asset.attack].duration<<'\n';
    auto& r=entities->registry;auto actor=r.find("spawn"),enemy=r.find("ai_automaton_refined_cross"),gate=r.find("cross_gate");
    if(!actor||!enemy||!gate)return fail("Refined entities");
    Health hp;EnemyBrain brain;EnemyMotion motion;BrainReport report;
    const Position home{0,.002f,-3};
    auto place=[&](Position p){auto t=r.get(actor)->spec.transform;t.position=p;return r.setTransform(actor,t);};
    if(!hp.initialize(r)||!brain.reset(r,enemy,home,true)||!motion.reset(asset,0,error))return false;
    auto step=[&](bool hit=false){
        if(hit)brain.interruptAttack();
        if(!brain.advance(r,hp,actor,nav,tree,1./120.,report))return false;
        return motion.update(!hp.canAct(r,enemy),hit,brain.follower().walking(),1./120.,error,brain.attackTime());
    };
    std::optional<Location> nearest;
    if(!nav.nearestReachable(home,{1.2f,.002f,-2},2,nearest)||!nearest||nearest->point[0]>.65f)return fail("Off-mesh projection");
    if(!place({1.2f,.002f,-.9f})||!step()||brain.follower().status()!=RouteStatus::following)return fail("Reachable pursuit");
    if(!brain.reset(r,enemy,home,true)||!place({0,.002f,-1.9f})||!step()||motion.state()!=EnemyMotionState::attack||hp.find(r,actor)->current!=100)return fail("Attack windup");
    for(int i=0;i<30;++i)if(!step()||report.attacked)return fail("Early cue");
    if(!step(true)||motion.state()!=EnemyMotionState::hit)return fail("Attack interruption");
    for(int i=0;i<70;++i)if(!step()||report.attacked)return fail("Cancelled cue");
    int pulses=0;
    for(int i=0;i<180&&pulses==0;++i){
        if(!step())return false;
        if(report.attacked){++pulses;if(motion.state()!=EnemyMotionState::attack||std::abs(motion.animation().playback().time/asset.avatar.rig.clips[*asset.attack].duration-attackCue)>.02)return fail("Animation cue alignment");}
    }
    if(pulses!=1||hp.find(r,actor)->current!=90)return fail("Single cue");
    if(!place({0,.002f,-1.55f})||!step()||brain.state()!=BrainState::attack)return fail("Hysteresis");
    if(!place({0,.002f,-1.2f})||!step()||brain.attacking()||brain.state()==BrainState::attack)return fail("Attack exit");
    hp.damage(r,{enemy,{},100,DamageKind::diagnostic});
    if(!step()||motion.state()!=EnemyMotionState::death||report.attacked)return fail("Death cancels");
    collision::Capsule p{{0,.3f,2},{0,1.5f,2},.3},occupant{{0,.3f,.05f},{0,1.5f,.05f},.3};
    doors.signal(gate,assets::TriggerAction::open,r);
    for(int i=0;i<4;++i)if(!doors.advance(.25,p,tree,error))return false;
    doors.signal(gate,assets::TriggerAction::close,r);
    bool blocked=false;
    for(int i=0;i<8;++i){if(!doors.advance(.25,p,tree,error,std::span<const collision::Capsule>(&occupant,1)))return false;blocked=blocked||doors.find(gate)->blocked;}
    if(!blocked||doors.find(gate)->fraction<=0)return fail("Enemy door occupancy");
    for(int i=0;i<4;++i)if(!doors.advance(.25,p,tree,error))return false;
    if(doors.find(gate)->fraction>1e-6)return fail("Door clears occupancy");
    hp.reset(r);if(!brain.reset(r,enemy,home,true)||!motion.reset(asset,0,error)||!doors.reset(tree,error)||brain.attacking())return fail("Refined reset");
    std::cout<<"REFINED PASS projection=1 hysteresis=1 cue=1 interrupt=1 death=1 door=1 reset=1\n";return true;
}
}
