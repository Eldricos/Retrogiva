// SPDX-License-Identifier: GPL-3.0-or-later
#include "collision/camera.h"
#include <algorithm>
#include <cmath>
namespace retrogiva::collision {
bool resolveCamera(const Bvh& b,const Vec3& anchor,const Vec3& desired,double dt,
                   const CameraConfig& cfg,CameraState& state,CameraResult& out){
    if(!std::isfinite(dt)||dt<0||dt>1||
       !std::isfinite(cfg.radius)||cfg.radius<1e-5||cfg.radius>1000||
       !std::isfinite(cfg.clearance)||cfg.clearance<0||cfg.clearance>1||
       !std::isfinite(cfg.recoverySpeed)||cfg.recoverySpeed<0||cfg.recoverySpeed>1000||
       (state.initialized&&(!std::isfinite(state.distance)||state.distance<0)))return false;
    Vec3 delta{};
    double length2=0;
    for(int i=0;i<3;++i){
        if(!std::isfinite(anchor[i])||!std::isfinite(desired[i])||
           std::abs(anchor[i])>1e6||std::abs(desired[i])>1e6)return false;
        delta[i]=desired[i]-anchor[i];
        length2+=double(delta[i])*delta[i];
    }
    const double length=std::sqrt(length2);
    std::optional<SweepHit> hit;
    if(!sweep(b,sphere(anchor,cfg.radius),delta,hit))return false;
    CameraResult next;
    next.obstructed=bool(hit);
    next.anchorBlocked=hit&&hit->initialOverlap;
    const double limit=hit?std::max(0.,length*hit->fraction-cfg.clearance):length;
    next.distance=state.initialized?std::min(limit,state.distance+cfg.recoverySpeed*dt):limit;
    next.position=anchor;
    if(length>0)for(int i=0;i<3;++i)
        next.position[i]=float(double(anchor[i])+double(delta[i])*next.distance/length);
    state={next.distance,true};out=next;return true;
}
}
