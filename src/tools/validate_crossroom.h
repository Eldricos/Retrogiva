// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "navigation/follower.h"
#include "game/doors.h"
#include "game/enemy_brain.h"
#include <iostream>
namespace retrogiva::tools {
inline bool validateCrossRoom(const assets::StaticScene& scene,std::string& error){
    using namespace navigation;
    using namespace game;
    NavMesh nav;std::unique_ptr<EntityScene> entities;
    collision::Bvh tree;Doors doors;
    if(!nav.build(scene,error)||!importEntities(scene,entities,error)||!doors.initialize(scene,*entities,tree,error))return false;
    auto fail=[&](const char* why){error=why;return false;};
    auto& r=entities->registry;auto gate=r.find("cross_gate");
    if(!gate||nav.doorCount()!=1||nav.components()!=1||nav.triangles().size()!=6)return fail("Cross-room topology");
    auto sync=[&](){auto d=doors.find(gate);return d&&nav.setDoor(d->node,d->fraction>=.99&&d->openRequested&&!d->locked);};
    Vec3 a{0,.002f,2},b{0,.002f,-3};
    Route route;
    if(!sync()||plan(nav,a,b,route)!=RouteStatus::unreachable||plan(nav,b,a,route)!=RouteStatus::unreachable)return fail("Closed bridge");
    collision::Capsule player{{0,.3f,2},{0,1.5f,2},.3};
    auto moveDoor=[&](assets::TriggerAction action){
        doors.signal(gate,action,r);
        for(int i=0;i<4;++i)if(!doors.advance(.25,player,tree,error)||!sync())return false;
        return true;
    };
    if(!moveDoor(assets::TriggerAction::open)||plan(nav,a,b,route)!=RouteStatus::following||plan(nav,b,a,route)!=RouteStatus::following)return fail("Open bridge");
    RouteFollower follower;
    if(!follower.reset(b)||follower.request(nav,a)!=RouteStatus::following)return fail("Route request");
    if(!moveDoor(assets::TriggerAction::close)||!follower.advance(nav,tree,1./120.)||follower.status()!=RouteStatus::blocked)return fail("Route invalidation");
    if(!moveDoor(assets::TriggerAction::open)||follower.request(nav,a)!=RouteStatus::following)return fail("Reopened route");
    for(int i=0;i<1200&&follower.status()==RouteStatus::following;++i)if(!follower.advance(nav,tree,1./120.))return false;
    if(follower.status()!=RouteStatus::arrived)return fail("Physical crossing");
    if(follower.request(nav,b)!=RouteStatus::following)return fail("Return request");
    for(int i=0;i<1200&&follower.status()==RouteStatus::following;++i)if(!follower.advance(nav,tree,1./120.))return false;
    if(follower.status()!=RouteStatus::arrived)return fail("Physical return");
    Health hp;EnemyBrain brain;BrainReport report;
    auto enemy=r.find("ai_automaton_cross"),actor=r.find("spawn");
    if(!enemy||!actor||!hp.initialize(r)||!brain.reset(r,enemy,b))return fail("Brain setup");
    auto t=r.get(actor)->spec.transform;t.position=a;
    if(!r.setTransform(actor,t))return false;
    for(int i=0;i<1200&&hp.find(r,actor)->current==100;++i)
        if(!brain.advance(r,hp,actor,nav,tree,1./120.,report))return false;
    if(hp.find(r,actor)->current!=90||brain.follower().state().feet[2]<=.6f)return fail("Cross-room pursuit");
    if(!doors.reset(tree,error)||!sync()||plan(nav,a,b,route)!=RouteStatus::unreachable)return fail("Reset bridge");
    std::cout<<"CROSSROOM PASS closed=1 open=1 invalidated=1 reopened=1 crossing=1 return=1 pursuit=1 reset=1\n";return true;
}
}
