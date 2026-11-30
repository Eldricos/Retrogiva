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
 check(resolveCamera(empty,{0,0,0},{0,0,4},.1,cfg,s,r)&&near(r.distance,2.98),"recover");
 check(resolveCamera(b,{0,0,0},{0,0,4},.1,cfg,s,r)&&near(r.distance,1.78),"reblock");
 check(resolveCamera(b,{0,0,1.95f},{0,0,4},.1,cfg,s,r)&&r.anchorBlocked&&r.distance==0,"overlap");
 check(resolveCamera(empty,{0,0,0},{0,0,0},.1,cfg,s,r)&&r.distance==0,"zero boom");
 check(!resolveCamera(empty,{0,0,0},{0,0,4},-1,cfg,s,r)&&s.distance==0&&r.distance==0,"transaction");
 CameraState fresh;
 check(resolveCamera(b,{0,0,4},{0,0,0},0,cfg,fresh,r)&&near(r.distance,1.78),"two sided");
 fresh={};check(resolveCamera(b,{0,0,0},{0,0,1},0,cfg,fresh,r)&&near(r.distance,1)&&!r.obstructed,"short boom");
 // Low ceiling: normal radius overlaps, reduced radius clears.
 CollisionWorld room;room.sources.resize(1);room.triangles={
 tri({-5,.15f,-5},{5,.15f,-5},{5,.15f,5}),
 tri({-5,.15f,-5},{5,.15f,5},{-5,.15f,5})};
 Bvh ceiling;std::string error;check(ceiling.build(room,error),"ceiling build");
 fresh={};check(resolveCamera(ceiling,{0,0,0},{0,0,3},0,cfg,fresh,r)&&
 r.reducedRadius&&!r.anchorBlocked&&near(r.distance,3)&&near(r.radiusUsed,.1),"low ceiling reduced radius");
 // Orbit endpoint must stay on desired ray, including when blocked.
 fresh={};check(resolveCamera(b,{0,0,0},{0,1,4},0,cfg,fresh,r)&&r.obstructed&&
 near(r.position[1]*4,r.position[2]),"oblique boom has no wall slide");
 // Two perpendicular walls: sweep each new orbit direction and check endpoint.
 auto cornerWorld=room;cornerWorld.triangles={
 tri({-5,-5,2},{5,-5,2},{5,5,2}),tri({-5,-5,2},{5,5,2},{-5,5,2}),
 tri({2,-5,-5},{2,5,-5},{2,5,5}),tri({2,-5,-5},{2,5,5},{2,-5,5})};
 Bvh corner;check(corner.build(cornerWorld,error),"corner build");fresh={};
 for(int i=0;i<=180;++i){
     float angle=float(i)*.01745329252f;
     Vec3 desired{3*std::sin(angle),0,3*std::cos(angle)};
     check(resolveCamera(corner,{0,0,0},desired,1./120.,cfg,fresh,r),"orbit");
     std::vector<Contact> hits;
     check(contacts(corner,sphere(r.position,r.radiusUsed),hits),"orbit contacts");
     for(auto& contact:hits)check(contact.separation>=-1e-5,"orbit penetration");
     check(near(r.position[1],0),"horizontal orbit");
 }
 return 0;
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
