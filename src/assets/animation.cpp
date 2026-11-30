// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/skinned_glb.h"
#include <algorithm>
#include <cmath>
#include <limits>
namespace retrogiva::assets {
namespace {
using Value=std::array<float,4>;
bool normalize(Value& v){
    double n=0;for(float x:v)n+=double(x)*x;
    if(!std::isfinite(n)||n<1e-20)return false;
    for(float& x:v)x=float(x/std::sqrt(n));
    return true;
}
bool evaluate(const AnimationChannel& c,double time,Value& out){
    const auto& times=c.times;
    if(times.empty())return false;
    bool cubic=c.interpolation==Interpolation::cubicSpline;
    if(c.values.size()!=times.size()*(cubic?3u:1u))return false;
    auto value=[&](size_t i)->const Value&{return c.values[cubic?3*i+1:i];};
    if(time<=times.front())out=value(0);
    else if(time>=times.back())out=value(times.size()-1);
    else{
        size_t b=size_t(std::upper_bound(times.begin(),times.end(),time)-times.begin()),a=b-1;
        double dt=double(times[b])-times[a],u=(time-times[a])/dt;
        if(c.interpolation==Interpolation::step)out=value(a);
        else if(cubic){
            double u2=u*u,u3=u2*u;
            for(size_t j=0;j<4;++j){
                double v=(2*u3-3*u2+1)*value(a)[j]+(u3-2*u2+u)*dt*c.values[3*a+2][j]
                    +(-2*u3+3*u2)*value(b)[j]+(u3-u2)*dt*c.values[3*b][j];
                if(!std::isfinite(v)||std::abs(v)>std::numeric_limits<float>::max())return false;
                out[j]=float(v);
            }
        }else if(c.interpolation==Interpolation::linear){
            auto x=value(a),y=value(b);
            double wa=1-u,wb=u;
            if(c.path==ChannelPath::rotation){
                double dot=0;for(size_t j=0;j<4;++j)dot+=double(x[j])*y[j];
                if(dot<0){dot=-dot;for(float& v:y)v=-v;}
                dot=std::clamp(dot,0.,1.);
                if(dot<.9995){
                    double angle=std::acos(dot),den=std::sin(angle);
                    wa=std::sin((1-u)*angle)/den;wb=std::sin(u*angle)/den;
                }
            }
            for(size_t j=0;j<4;++j)out[j]=float(wa*x[j]+wb*y[j]);
        }else return false;
    }
    for(float x:out)if(!std::isfinite(x))return false;
    return c.path!=ChannelPath::rotation||normalize(out);
}
}
bool sampleClip(const SkinnedAsset& asset,size_t index,double seconds,Playback playback,
                std::vector<LocalPose>& out,std::string& error){
    out.clear();error.clear();
    auto fail=[&](const char* m){error=m;return false;};
    if(index>=asset.clips.size()||!std::isfinite(seconds)||
       (playback!=Playback::clamp&&playback!=Playback::loop))return fail("Invalid clip/time");
    const auto& clip=asset.clips[index];
    double duration=clip.duration;
    if(!std::isfinite(duration)||duration<0)return fail("Invalid duration");
    double time=std::clamp(seconds,0.,duration);
    if(playback==Playback::loop&&duration>0){
        time=std::fmod(seconds,duration);if(time<0)time+=duration;
    }
    std::vector<LocalPose> pose;pose.reserve(asset.nodes.size());
    for(const auto& n:asset.nodes)pose.push_back({n.translation,n.scale,n.rotation,n.local,n.matrixAuthored});
    for(const auto& c:clip.channels){
        if(c.node>=pose.size()||pose[c.node].matrixAuthored)return fail("Invalid channel target");
        Value v{};if(!evaluate(c,time,v))return fail("Animation evaluation failed");
        auto& p=pose[c.node];
        switch(c.path){
        case ChannelPath::translation:std::copy_n(v.begin(),3,p.translation.begin());break;
        case ChannelPath::scale:std::copy_n(v.begin(),3,p.scale.begin());break;
        case ChannelPath::rotation:p.rotation=v;break;
        default:return fail("Invalid channel path");
        }
    }
    out=std::move(pose);return true;
}
}
