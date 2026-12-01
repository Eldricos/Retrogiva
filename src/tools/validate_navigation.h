// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "navigation/navmesh.h"
#include <iostream>
#include <cmath>
namespace retrogiva::tools {
inline bool inspectNavigation(const assets::StaticScene& scene,bool validate,std::string& error){
    navigation::NavMesh nav;if(!nav.build(scene,error))return false;
    std::cout<<"NAVIGATION PASS sources="<<nav.sources()<<" triangles="<<nav.triangles().size()<<" links="<<nav.links()<<" components="<<nav.components()<<'\n';
    if(!validate)return true;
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
    std::cout<<"NAVIGATION VALIDATED triangles=22 components=2 ramp=1 hole=1\n";return true;
}
}
