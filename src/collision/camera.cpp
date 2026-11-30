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
    next.radiusUsed=cfg.radius;
    // The normal camera sphere may overlap a ceiling even though the
    // character's eye is clear. Try a smaller sphere along the same boom,
    // never push the eye up or sideways along a contact normal.
    if(hit&&hit->initialOverlap){
        const double smaller=std::min(cfg.radius,.10);
        if(smaller<cfg.radius){
            std::optional<SweepHit> retry;
            if(!sweep(b,sphere(anchor,smaller),delta,retry))return false;
            if(!retry||!retry->initialOverlap){
                hit=retry;next.radiusUsed=smaller;next.reducedRadius=true;
            }
        }
    }
    next.obstructed=bool(hit);
    next.anchorBlocked=hit&&hit->initialOverlap;
    const double limit=hit?std::max(0.,length*hit->fraction-cfg.clearance):length;
    next.limit=limit;
    next.distance=state.initialized?std::min(limit,state.distance+cfg.recoverySpeed*dt):limit;
    next.position=anchor;
    if(length>0)for(int i=0;i<3;++i)
        next.position[i]=float(double(anchor[i])+double(delta[i])*next.distance/length);
    state={next.distance,true};out=next;return true;
}

bool resolveFollowCamera(const Bvh& b,const Vec3& feet,double yaw,double requestedPitch,
                         double dt,FollowCameraState& state,FollowCameraResult& out){
    if(!std::isfinite(yaw)||!std::isfinite(requestedPitch)||std::abs(requestedPitch)>1.45+1e-6||
       !std::isfinite(dt)||dt<0||dt>.25||
       (state.initialized&&(!std::isfinite(state.pitch)||std::abs(state.pitch)>1.451||
        !std::isfinite(state.boom.distance)||state.boom.distance<0)))return false;
    for(float x:feet)if(!std::isfinite(x)||std::abs(x)>999990)return false;
    // Torso framing gives headroom beneath the diagnostic 1.85m ceiling.
    Vec3 anchor=feet;anchor[1]+=1.25f;
    constexpr double length=3., minHorizontal=.85, returnMargin=.10;
    constexpr double recovery=18., pitchRecovery=5.;
    CameraConfig cfg;cfg.recoverySpeed=recovery;
    auto direction=[&](double pitch,double distance){
        return Vec3{float(-std::sin(yaw)*std::cos(pitch)*distance),
                    float(-std::sin(pitch)*distance),
                    float(std::cos(yaw)*std::cos(pitch)*distance)};
    };
    auto query=[&](double pitch,CameraResult& result){
        auto delta=direction(pitch,length),desired=anchor;
        for(int i=0;i<3;++i)desired[i]+=delta[i];
        CameraState fresh;
        return resolveCamera(b,anchor,desired,0,cfg,fresh,result);
    };
    auto usable=[&](double pitch,const CameraResult& r,double extra){
        // Bounding cylinder around avatar, includes limbs and camera/near plane
        // margin. Horizontal separation is independent of look pitch.
        return !r.anchorBlocked&&r.limit*std::cos(pitch)>=minHorizontal+extra;
    };
    CameraResult chosen;
    double preferred=std::clamp(requestedPitch,-1.45,1.45),goal=preferred;
    if(!query(preferred,chosen))return false;
    double extra=state.fallback?returnMargin:0;
    bool found=usable(preferred,chosen,extra);
    // Pitch convention: negative means looking down, camera above target.
    // Search toward horizontal in 0.15 rad steps; if necessary search the
    // opposite side of horizontal. Keep yaw and input pitch untouched.
    if(!found){
        double sign=preferred<0?1.:-1.;
        for(int i=1;i<=10&&!found;++i){
            double candidate=preferred+sign*.15*i;
            if((preferred<0&&candidate>0)||(preferred>=0&&candidate<0))candidate=0;
            CameraResult q;if(!query(candidate,q))return false;
            if(usable(candidate,q,extra)){goal=candidate;chosen=q;found=true;}
            if(candidate==0)break;
        }
        for(int i=1;i<=4&&!found;++i){
            double candidate=sign*.15*i;
            CameraResult q;if(!query(candidate,q))return false;
            if(usable(candidate,q,extra)){goal=candidate;chosen=q;found=true;}
        }
    }
    FollowCameraResult next;next.target=anchor;FollowCameraState ns=state;
    ns.initialized=true;
    if(!found){
        // Preserve manual third-person preference; do not render avatar.
        // Query the eye point separately; if even that overlaps, use torso.
        Vec3 eye=feet;eye[1]+=1.6f;
        CameraState fresh;CameraResult q;
        if(!resolveCamera(b,eye,eye,0,cfg,fresh,q))return false;
        if(q.anchorBlocked){
            fresh={};if(!resolveCamera(b,anchor,anchor,0,cfg,fresh,q))return false;
        }
        next.camera=q;next.pitch=preferred;next.fallback=true;
        ns.fallback=true;ns.adjusted=false;ns.pitch=preferred;ns.boom={};
        state=ns;out=next;return true;
    }
    double pitch=goal;
    // Safety changes are immediate. Recovery toward the requested angle is
    // rate limited only when the intermediate ray also has usable clearance.
    if(state.initialized&&!state.fallback&&std::abs(goal-state.pitch)>1e-8){
        // Do not add lag to ordinary mouse look: only smooth an existing
        // automatic correction on its way back to preferred pitch.
        bool returning=state.adjusted&&std::abs(goal-preferred)<1e-8&&std::abs(state.pitch-preferred)>1e-8;
        if(returning){
            double candidate=state.pitch+std::clamp(goal-state.pitch,-pitchRecovery*dt,pitchRecovery*dt);
            CameraResult q;if(!query(candidate,q))return false;
            if(usable(candidate,q,0)){pitch=candidate;chosen=q;}
        }
    }
    double minimum=minHorizontal/std::cos(pitch);
    double distance=chosen.limit;
    if(state.initialized&&!state.fallback&&state.boom.initialized)
        distance=std::min(chosen.limit,std::max(minimum,state.boom.distance+recovery*dt));
    auto delta=direction(pitch,distance);
    chosen.position=anchor;
    for(int i=0;i<3;++i)chosen.position[i]+=delta[i];
    chosen.distance=distance;
    next.camera=chosen;next.pitch=pitch;next.adjusted=std::abs(pitch-preferred)>1e-5;
    ns.pitch=pitch;ns.fallback=false;ns.adjusted=next.adjusted;ns.boom={distance,true};
    state=ns;out=next;return true;
}
}
