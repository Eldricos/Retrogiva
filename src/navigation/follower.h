// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "navigation/path.h"
#include "collision/character.h"
namespace retrogiva::navigation {
class RouteFollower {
public:
    bool reset(const Vec3& feet);
    RouteStatus request(const NavMesh&,const Vec3& goal);
    // Collision-aware motion on the existing fixed-tick capsule controller.
    // Stops on sustained lack of progress or departure from authored surface.
    bool advance(const NavMesh&,const collision::Bvh&,double dt);
    void stop(){status_=RouteStatus::idle;route_={};next_=0;stall_=0;walking_=false;}
    const Route& route()const{return route_;}
    RouteStatus status()const{return status_;}
    const collision::CharacterState& state()const{return controller_.state();}
    size_t waypoint()const{return next_;}
    bool walking()const{return walking_;}
    float yaw()const{return yaw_;}
private:
    collision::CharacterController controller_;
    Route route_;
    RouteStatus status_=RouteStatus::idle;
    size_t next_=0;
    double stall_=0;
    bool walking_=false;
    float yaw_=3.14159265f;
};
}
