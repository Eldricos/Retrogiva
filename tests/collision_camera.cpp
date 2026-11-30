// SPDX-License-Identifier: GPL-3.0-or-later
#include "collision/camera.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <limits>
using namespace retrogiva::collision;
void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
bool near(double a,double b){return std::abs(a-b)<1e-4;}
Triangle tri(Vec3 a,Vec3 b,Vec3 c){Triangle t;t.vertices={a,b,c};return t;}
Bvh wall(){CollisionWorld w;w.sources.resize(1);w.triangles={
 tri({-5,-5,2},{5,-5,2},{5,5,2}),tri({-5,-5,2},{5,5,2},{-5,5,2})};
 Bvh b;std::string e;check(b.build(w,e),"build");return b;}
int main(){try{
 Bvh empty;auto b=wall();CameraConfig cfg;CameraState s;CameraResult r;
 check(resolveCamera(empty,{0,0,0},{0,0,4},0,cfg,s,r)&&near(r.distance,4)&&!r.obstructed,"free");
 check(resolveCamera(b,{0,0,0},{0,0,4},0,cfg,s,r)&&near(r.distance,1.78)&&r.obstructed,"instant retract");
 check(resolveCamera(empty,{0,0,0},{0,0,4},.1,cfg,s,r)&&near(r.distance,2.08),"recover");
 check(resolveCamera(b,{0,0,0},{0,0,4},.1,cfg,s,r)&&near(r.distance,1.78),"reblock");
 check(resolveCamera(b,{0,0,1.9f},{0,0,4},.1,cfg,s,r)&&r.anchorBlocked&&r.distance==0,"overlap");
 check(resolveCamera(empty,{0,0,0},{0,0,0},.1,cfg,s,r)&&r.distance==0,"zero boom");
 check(!resolveCamera(empty,{0,0,0},{0,0,4},-1,cfg,s,r)&&s.distance==0&&r.distance==0,"transaction");
 CameraState fresh;
 check(resolveCamera(b,{0,0,4},{0,0,0},0,cfg,fresh,r)&&near(r.distance,1.78),"two sided");
 fresh={};check(resolveCamera(b,{0,0,0},{0,0,1},0,cfg,fresh,r)&&near(r.distance,1)&&!r.obstructed,"short boom");
 return 0;
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
