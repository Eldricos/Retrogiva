// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "navigation/follower.h"
#include "game/doors.h"
#include <iostream>
#include <cmath>
namespace retrogiva::tools {
inline bool validateRoutes(const assets::StaticScene& scene,std::string& error){
    using namespace navigation;
    NavMesh nav;std::unique_ptr<game::EntityScene> entities;
    if(!nav.build(scene,error)||!game::importEntities(scene,entities,error))return false;
    collision::Bvh tree;game::Doors doors;
    if(!doors.initialize(scene,*entities,tree,error))return false;
    auto fail=[&](const char* e){error=e;return false;};
    Route route;
    if(plan(nav,{-3,0,3},{7,1.5f,-1},route)!=RouteStatus::unreachable)return fail("Disconnected route");
    if(plan(nav,{-3,0,3},{0,0,0},route)!=RouteStatus::offMesh)return fail("Off mesh goal");
    RouteFollower agent;
    auto run=[&](Vec3 start,Vec3 goal,RouteStatus expected){
        if(!agent.reset(start)||agent.request(nav,goal)!=RouteStatus::following)return false;
        for(int i=0;i<3600&&agent.status()==RouteStatus::following;++i)
            if(!agent.advance(nav,tree,1./120.))return false;
        return agent.status()==expected;
    };
    // Left corridor around obstacle, and the accepted continuous ramp.
    if(!run({-3,.002f,3},{0,1,-8},RouteStatus::arrived))return fail("Route around obstacle to landing");
    if(std::abs(agent.state().feet[1]-1)>.08)return fail("Route landing height");
    if(!run({0,1.002f,-8},{-3,0,3},RouteStatus::arrived))return fail("Return route");
    if(!run({3,.002f, .8f},{3,0,-.8f},RouteStatus::blocked))return fail("Closed gate blocked route");
    auto gate=entities->registry.find("route_gate");
    if(doors.signal(gate,assets::TriggerAction::open,entities->registry)!=game::DoorResult::opening)return fail("Gate signal");
    collision::Capsule player{{-3,.3f,3},{-3,1.5f,3},.3};
    for(int i=0;i<4;++i)if(!doors.advance(.25,player,tree,error))return false;
    if(!run({3,.002f,.8f},{3,0,-.8f},RouteStatus::arrived))return fail("Open gate route");
    std::cout<<"ROUTE PASS obstacle=1 ramp=1 unreachable=1 blocked=1 reopened=1\n";return true;
}
}
