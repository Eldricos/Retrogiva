// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "collision/bvh.h"
namespace retrogiva::collision {
// Endpoints are sphere centres. Equal endpoints represent a sphere.
struct Capsule {Vec3 a{},b{};double radius=.3;};
struct Contact {
    size_t triangle=0,source=0;
    Vec3 point{},axisPoint{},normal{};
    double separation=0;
};
struct SweepHit : Contact {
    double fraction=0;
    bool initialOverlap=false;
    bool conservative=false;
};
struct SweepStats {QueryStats broadPhase;size_t candidates=0,iterations=0;};
// Closed overlap within 1e-6 m. False denotes invalid input.
bool contacts(const Bvh&,const Capsule&,std::vector<Contact>&,SweepStats* stats=nullptr);
// Earliest blocking contact; initial penetration reported even if separating.
// Initial tangent/separating touches ignored. Translation only.
bool sweep(const Bvh&,const Capsule&,const Vec3& displacement,std::optional<SweepHit>&,SweepStats* stats=nullptr);
inline Capsule sphere(const Vec3& center,double radius){return {center,center,radius};}
}
