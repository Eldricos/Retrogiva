// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "navigation/navmesh.h"
#include "tools/validate_routes.h"
#include "tools/validate_crossroom.h"
#include "collision/character.h"
#include <iostream>
#include <cmath>
namespace retrogiva::tools {
inline bool inspectNavigation(const assets::StaticScene& scene,bool validate,std::string& error){
    navigation::NavMesh nav;if(!nav.build(scene,error))return false;
    std::cout<<"NAVIGATION PASS sources="<<nav.sources()<<" triangles="<<nav.triangles().size()<<" links="<<nav.links()<<" components="<<nav.components()<<'\n';
    if(!validate)return true;
    if(nav.doorCount())return validateCrossRoom(scene,error);
    for(const auto& n:scene.nodes)if(n.active&&n.metadata.id=="route_automaton")return validateRoutes(scene,error);
    auto fail=[&](const char* e){error=e;return false;};
    if(nav.sources()!=6||nav.triangles().size()!=22||nav.links()!=21||nav.components()!=2)return fail("Navigation topology");
    std::optional<navigation::Location> l;
    auto at=[&](reluva::gfx::Vec3 p){return nav.locate(p,.25,l)&&l.has_value();};
    if(!at({-3,0,3}))return fail("Spawn locate");
    auto main=l->component;
    if(!at({0,.5f,-6})||l->component!=main||std::abs(l->point[1]-.5f)>1e-5)return fail("Ramp locate");
    if(!at({0,1,-8})||l->component!=main)return fail("Landing connectivity");
    if(!at({7,1.5f,-1})||l->component==main)return fail("Island connectivity");
    if(!nav.locate({0,0,0},.25,l)||l)return fail("Obstacle exclusion");
    if(!nav.locate({0,0,-8},.25,l)||l)return fail("Vertical exclusion");
    // Exercise the real capsule controller, not just abstract connectivity.
    collision::CollisionWorld geometry;collision::Bvh tree;
    if(!collision::build(scene,geometry,error)||!tree.build(geometry,error))return false;
    collision::CharacterController player;
    if(!player.reset({},{0,.002f,-4.5f}))return fail("Traversal spawn");
    auto walk=[&](float z,float destination){
        for(int i=0;i<360;++i){
            collision::CharacterReport report;
            if(!player.advance(tree,{0,z},1./120.,&report)||report.stuck)return false;
            if((z<0&&player.state().feet[2]<=destination)||(z>0&&player.state().feet[2]>=destination))return true;
        }
        return false;
    };
    if(!walk(-1,-8)||!player.state().grounded||std::abs(player.state().feet[1]-1.f)>.05f)
        return fail("Physical ramp ascent/landing traversal");
    if(!walk(1,-4.5f)||!player.state().grounded||std::abs(player.state().feet[1])>.05f)
        return fail("Physical landing descent");
    std::cout<<"NAVIGATION TRAVERSAL PASS ascent=1 descent=1\n";
    std::cout<<"NAVIGATION VALIDATED triangles=22 components=2 ramp=1 hole=1\n";return true;
}
}
