// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/animation_player.h"
#include <algorithm>
#include <cmath>
#include <limits>
namespace retrogiva::assets {
namespace {
bool quaternion(const std::array<float,4>& q){
    double n=0;for(float x:q)n+=double(x)*x;
    return std::isfinite(n)&&std::abs(n-1)<=.002;
}
bool slerp(const std::array<float,4>& a,const std::array<float,4>& b,double w,std::array<float,4>& out){
    if(!quaternion(a)||!quaternion(b))return false;
    double dot=0,na=0,nb=0;
    for(size_t j=0;j<4;++j){dot+=double(a[j])*b[j];na+=double(a[j])*a[j];nb+=double(b[j])*b[j];}
    na=std::sqrt(na);nb=std::sqrt(nb);dot/=na*nb;
    double sign=dot<0?-1:1;dot=std::clamp(std::abs(dot),0.,1.);
    double wa=1-w,wb=w;
    if(dot<.9995){double theta=std::acos(dot),den=std::sin(theta);wa=std::sin((1-w)*theta)/den;wb=std::sin(w*theta)/den;}
    double n=0;
    for(size_t j=0;j<4;++j){out[j]=float(wa*a[j]/na+sign*wb*b[j]/nb);n+=double(out[j])*out[j];}
    if(!std::isfinite(n)||n<1e-20)return false;
    for(float& x:out)x=float(x/std::sqrt(n));
    return true;
}
bool canonical(const SkinnedAsset& asset,ClipPlayback& p){
    if(p.clip>=asset.clips.size()||!std::isfinite(p.time)||!std::isfinite(p.speed)||
       std::abs(p.speed)>1000||(p.mode!=Playback::loop&&p.mode!=Playback::clamp))return false;
    double d=asset.clips[p.clip].duration;
    if(!std::isfinite(d)||d<0)return false;
    if(p.mode==Playback::loop&&d>0){p.time=std::fmod(p.time,d);if(p.time<0)p.time+=d;}
    else p.time=std::clamp(p.time,0.,d);
    return true;
}
bool tick(const SkinnedAsset& asset,ClipPlayback& p,double dt){
    p.time+=dt*p.speed;return canonical(asset,p);
}
bool sample(const SkinnedAsset& asset,const ClipPlayback& p,std::vector<LocalPose>& out,std::string& error){
    return sampleClip(asset,p.clip,p.time,p.mode,out,error);
}
bool fail(std::string& error,const char* msg){error=msg;return false;}
}
bool blendLocalPoses(std::span<const LocalPose> a,std::span<const LocalPose> b,
                     double weight,std::vector<LocalPose>& out,std::string& error){
    error.clear();
    // Build separately to keep aliasing harmless even if a caller violates
    // the documented non-aliasing convention.
    std::vector<LocalPose> next;
    auto reject=[&](const char* msg){out.clear();return fail(error,msg);};
    if(a.size()!=b.size()||!std::isfinite(weight)||weight<0||weight>1)return reject("Invalid blend size or weight");
    next.reserve(a.size());
    for(size_t i=0;i<a.size();++i){
        const auto& x=a[i];const auto& y=b[i];LocalPose p=x;
        if(x.matrixAuthored!=y.matrixAuthored)return reject("Incompatible pose representation");
        if(x.matrixAuthored){
            if(x.matrix!=y.matrix)return reject("Cannot blend different authored matrices");
            for(float v:x.matrix)if(!std::isfinite(v))return reject("Nonfinite matrix");
        }else{
            for(size_t j=0;j<3;++j){
                if(!std::isfinite(x.translation[j])||!std::isfinite(y.translation[j])||
                   !std::isfinite(x.scale[j])||!std::isfinite(y.scale[j]))return reject("Nonfinite TRS");
                p.translation[j]=float((1-weight)*x.translation[j]+weight*y.translation[j]);
                p.scale[j]=float((1-weight)*x.scale[j]+weight*y.scale[j]);
            }
            if(!slerp(x.rotation,y.rotation,weight,p.rotation))return reject("Invalid blend quaternion");
        }
        // Keep endpoints exactly as sampled (including quaternion sign).
        next.push_back(weight==0?x:weight==1?y:p);
    }
    out=std::move(next);return true;
}
bool AnimationPlayer::reset(const SkinnedAsset& asset,ClipPlayback p,std::string& error){
    error.clear();
    if(!canonical(asset,p))return fail(error,"Invalid playback");
    std::vector<LocalPose> next;
    if(!sample(asset,p,next,error))return false;
    asset_=&asset;target_=source_=p;duration_=elapsed_=0;frozen_=false;snapshot_.clear();current_=std::move(next);
    return true;
}
bool AnimationPlayer::transition(ClipPlayback p,double duration,std::string& error){
    error.clear();
    if(!asset_||!std::isfinite(duration)||duration<0||!canonical(*asset_,p))return fail(error,"Invalid transition");
    if(p.clip==target_.clip&&p.mode==target_.mode&&p.speed==target_.speed)return true;
    if(duration==0)return reset(*asset_,p,error);
    std::vector<LocalPose> dest,validation;
    if(!sample(*asset_,p,dest,error)||!blendLocalPoses(current_,dest,0,validation,error))return false;
    bool interrupted=transitioning();
    source_=target_;target_=p;duration_=duration;elapsed_=0;frozen_=interrupted;
    if(interrupted)snapshot_=current_;else snapshot_.clear();
    return true;
}
bool AnimationPlayer::advance(double seconds,std::string& error){
    error.clear();
    if(!asset_||!std::isfinite(seconds)||seconds<0)return fail(error,"Invalid playback delta");
    ClipPlayback target=target_,source=source_;
    if(!tick(*asset_,target,seconds))return fail(error,"Invalid target clock");
    std::vector<LocalPose> dest,next,from;
    if(!sample(*asset_,target,dest,error))return false;
    double elapsed=elapsed_;
    bool active=transitioning();
    if(active)elapsed+=std::min(seconds,duration_-elapsed);
    if(active&&elapsed<duration_){
        if(frozen_)from=snapshot_;
        else if(!tick(*asset_,source,seconds))return fail(error,"Invalid source clock");
        else if(!sample(*asset_,source,from,error))return false;
        if(!blendLocalPoses(from,dest,elapsed/duration_,next,error))return false;
    }else next=std::move(dest);
    target_=target;source_=source;elapsed_=elapsed;current_=std::move(next);
    if(active&&elapsed>=duration_){duration_=elapsed_=0;frozen_=false;snapshot_.clear();source_=target_;}
    return true;
}
}
