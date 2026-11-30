// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/animation_player.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace retrogiva::assets;
void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
bool near(double a,double b){return std::abs(a-b)<1e-5;}
AnimationClip clip(float duration,float start,float end){
    AnimationClip c;c.duration=duration;
    AnimationChannel ch;ch.node=0;ch.times={0,duration};ch.values={{start,0,0,0},{end,0,0,0}};
    c.channels.push_back(ch);return c;
}
int main(){try{
    SkinnedAsset a;a.nodes.resize(2);a.nodes[1].parent=0;a.nodes[1].translation={0,2,0};
    a.parentFirst={0,1};a.clips={clip(2,0,2),clip(4,10,14),clip(1,20,21)};
    std::string e;AnimationPlayer p;
    check(!p.advance(0,e),"unbound");
    check(p.reset(a,{0,.5,1,Playback::loop},e),"reset");
    check(p.transition({1,1,2,Playback::loop},1,e),"transition");
    check(near(p.pose()[0].translation[0],.5),"no start pop");
    check(p.advance(.25,e)&&near(p.blendWeight(),.25),"progress");
    // source=.75, target=11.5; quarter blend.
    check(near(p.pose()[0].translation[0],3.4375),"independent clocks");
    check(p.transition({1,0,2,Playback::loop},1,e)&&near(p.blendWeight(),.25),"same target no restart");
    double before=p.pose()[0].translation[0];
    check(p.transition({2,0,1,Playback::clamp},.5,e)&&near(p.pose()[0].translation[0],before),"interrupt continuity");
    check(p.advance(.25,e)&&near(p.pose()[0].translation[0],(before+20.25)/2),"frozen interrupt source");
    check(p.advance(.5,e)&&!p.transitioning()&&near(p.pose()[0].translation[0],20.75),"overshoot advances target");
    check(p.advance(2,e)&&near(p.pose()[0].translation[0],21),"clamped end");
    check(p.transition({0,.25,-1,Playback::loop},0,e)&&near(p.pose()[0].translation[0],.25),"instant switch");
    check(p.advance(.5,e)&&near(p.playback().time,1.75),"reverse wrap");
    check(!p.advance(-1,e)&&near(p.playback().time,1.75),"bad delta transactional");
    check(!p.transition({99,0,1,Playback::loop},1,e)&&near(p.pose()[0].translation[0],1.75),"bad target transactional");
    check(!p.reset(a,{0,0,std::numeric_limits<double>::infinity(),Playback::loop},e)&&near(p.playback().time,1.75),"bad reset transactional");
    check(p.reset(a,{0,0,0,Playback::loop},e)&&p.advance(10,e)&&near(p.playback().time,0),"pause");
    check(p.transition({1,0,1,Playback::loop},1,e)&&p.advance(1,e)&&near(p.pose()[0].translation[0],11),"exact completion");
    EvaluatedPose ev;check(evaluatePose(a,p.pose(),ev,e)&&near(ev.world[1][12],11)&&near(ev.world[1][13],2),"hierarchy integration");
    std::vector<LocalPose> x,y,z;defaultLocalPose(a,x);y=x;
    y[0].translation={4,0,0};y[0].scale={3,1,1};y[0].rotation={0,0,1,0};
    check(blendLocalPoses(x,y,.5,z,e)&&near(z[0].translation[0],2)&&near(z[0].scale[0],2)&&near(z[0].rotation[2],.70710678),"TRS");
    y[0].rotation={0,0,0,-1};check(blendLocalPoses(x,y,.5,z,e)&&near(z[0].rotation[3],1),"antipodal");
    check(blendLocalPoses(x,y,1,z,e)&&z[0].rotation==y[0].rotation,"exact endpoint");
    x[1].matrixAuthored=y[1].matrixAuthored=true;
    x[1].matrix=y[1].matrix=reluva::gfx::identity();x[1].matrix[4]=y[1].matrix[4]=.5f;
    check(blendLocalPoses(x,y,.5,z,e)&&z[1].matrix==x[1].matrix,"matrix preservation");
    y[1].matrix[4]=0;check(!blendLocalPoses(x,y,.5,z,e)&&z.empty(),"different matrices");
    y=x;y[0].rotation={0,0,0,0};check(!blendLocalPoses(x,y,.5,z,e),"bad rotation");
    check(!blendLocalPoses(x,x,1.1,z,e),"bad weight");
    AnimationClip zero;zero.duration=0;a.clips.push_back(zero);
    check(p.reset(a,{3,100,1,Playback::loop},e)&&p.advance(100,e)&&near(p.playback().time,0),"zero duration");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
