// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/enemy_brain.h"
#include "game/doors.h"
#include <iostream>
namespace retrogiva::tools {
inline bool validateBehaviour(const assets::StaticScene& scene,std::string& error){
    using namespace game;
    std::unique_ptr<EntityScene> entities;navigation::NavMesh nav;
    if(!importEntities(scene,entities,error)||!nav.build(scene,error))return false;
    auto& r=entities->registry;Health hp;Doors doors;collision::Bvh tree;
    if(!hp.initialize(r)||!doors.initialize(scene,*entities,tree,error))return false;
    auto fail=[&](const char* why){error=why;return false;};
    auto a=r.find("ai_automaton_a"),b=r.find("ai_automaton_b"),player=r.find("spawn");
    if(!a||!b||!player||nav.triangles().size()!=16)return fail("Behaviour scene topology");
    auto home=r.get(a)->spec.transform.position,homeB=r.get(b)->spec.transform.position;
    EnemyBrain brain,other;
    if(!brain.reset(r,a,home)||!other.reset(r,b,homeB))return fail("Brain reset");
    auto place=[&](Position p){auto t=r.get(player)->spec.transform;t.position=p;return r.setTransform(player,t);};
    BrainReport report,reportB;
    auto step=[&](){return brain.advance(r,hp,player,nav,tree,1./120.,report);};
    if(!place({0,.002f,7})||!step()||report.visible||brain.state()!=BrainState::idle)return fail("Out of range");
    // A at (-3,-3); this segment passes through the central obstacle.
    if(!place({1.1f,.002f,1.1f})||!step()||report.visible)return fail("Cover occlusion");
    if(!place({-3,.002f,0})||!step()||!report.visible||brain.state()!=BrainState::pursuing)return fail("Detection");
    if(!other.advance(r,hp,player,nav,tree,1./120.,reportB)||reportB.visible||other.state()!=BrainState::idle)return fail("Independent perception");
    for(int i=0;i<1200&&hp.find(r,player)->current==100;++i)if(!step())return fail("Pursuit update");
    if(hp.find(r,player)->current!=90||brain.state()!=BrainState::attack)return fail("Pursuit/attack");
    for(int i=0;i<60;++i)if(!step()||report.attacked)return fail("Attack cooldown");
    if(!place({-8,.002f,8})||!step()||brain.state()!=BrainState::searching)return fail("Last seen memory");
    for(int i=0;i<3600&&brain.state()!=BrainState::idle;++i)if(!step())return fail("Return update");
    if(brain.state()!=BrainState::idle)return fail("Return home");
    if(!place({home[0],home[1],home[2]+.9f}))return fail("Close player");
    hp.reset(r);
    for(int i=0;i<2400&&hp.canAct(r,player);++i)if(!step())return fail("Lethal update");
    if(hp.canAct(r,player)||!step()||report.attacked)return fail("Player death guard");
    hp.reset(r);hp.damage(r,{a,{},100,DamageKind::diagnostic});
    if(!step()||brain.state()!=BrainState::dead||report.attacked)return fail("Enemy death guard");
    hp.reset(r);if(!brain.reset(r,a,home)||brain.state()!=BrainState::idle)return fail("Reset state");
    std::cout<<"BEHAVIOUR PASS detection=1 cover=1 pursuit=1 cooldown=1 memory=1 return=1 death=1 independent=1\n";return true;
}
}
