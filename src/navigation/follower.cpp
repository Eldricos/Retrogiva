// SPDX-License-Identifier: GPL-3.0-or-later
#include "navigation/follower.h"
#include <algorithm>
#include <cmath>
namespace retrogiva::navigation {
bool RouteFollower::reset(const Vec3& feet){
    collision::CharacterConfig cfg;cfg.speed=1.6;
    if(!controller_.reset(cfg,feet))return false;
    stop();yaw_=3.14159265f;return true;
}
RouteStatus RouteFollower::request(const NavMesh& nav,const Vec3& goal){
    stop();status_=plan(nav,state().feet,goal,route_);next_=1;return status_;
}
bool RouteFollower::advance(const NavMesh& nav,const collision::Bvh& tree,double dt){
    if(!std::isfinite(dt)||dt<0||dt>.25)return false;
    walking_=false;
    if(status_!=RouteStatus::following)return true;
    // Invalidate a remaining route immediately if its doorway closes.
    for(size_t k=std::max(size_t(1),next_);k<route_.triangles.size();++k)
        if(!nav.edgeOpen(route_.triangles[k-1],route_.triangles[k])){status_=RouteStatus::blocked;return true;}
    auto before=state().feet;
    auto dist=[&](const Vec3& p){return std::hypot(double(p[0])-before[0],double(p[2])-before[2]);};
    // Tight waypoint tolerance limits corner cutting; reduce speed near waypoint.
    while(next_<route_.points.size()&&dist(route_.points[next_])<.025&&std::abs(before[1]-route_.points[next_][1])<.16)++next_;
    if(next_==route_.points.size()){status_=RouteStatus::arrived;return true;}
    auto goal=route_.points[next_];double d=dist(goal);
    collision::CharacterInput input{};
    if(d>1e-8){
        double scale=std::min(1.,d/(controller_.config().speed*std::max(dt,collision::characterTick)));
        input={float((goal[0]-before[0])/d*scale),float((goal[2]-before[2])/d*scale)};
    }
    auto candidate=controller_;collision::CharacterReport report;
    if(!candidate.advance(tree,input,dt,&report))return false;
    auto after=candidate.state().feet;std::optional<Location> loc;
    if(!nav.locate(after,.25,loc))return false;
    if(!loc||loc->component!=nav.triangles()[route_.triangles.front()].component){status_=RouteStatus::blocked;return true;}
    double moved=std::hypot(double(after[0])-before[0],double(after[2])-before[2]);
    double remaining=std::hypot(double(after[0])-goal[0],double(after[2])-goal[2]);
    if(report.ticks){
        if(d-remaining<.0001||report.stuck)stall_+=report.ticks*collision::characterTick;else stall_=0;
        if(stall_>=.75){status_=RouteStatus::blocked;return true;}
        walking_=moved>1e-5;
        if(walking_)yaw_=float(std::atan2(after[0]-before[0],-(after[2]-before[2])));
    }
    controller_=candidate;return true;
}
}
