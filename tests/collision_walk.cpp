// SPDX-License-Identifier: GPL-3.0-or-later
#include "collision/character.h"
#include "collision/camera.h"
#include <iostream>
#include <stdexcept>
#include <cmath>
using namespace retrogiva::collision;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
void quad(CollisionWorld& w,Vec3 a,Vec3 b,Vec3 c,Vec3 d){
    Triangle t;t.vertices={a,b,c};w.triangles.push_back(t);
    t.vertices={a,c,d};w.triangles.push_back(t);
}
int main(){try{
    CollisionWorld w;w.sources.resize(1);
    quad(w,{-10,0,-10},{10,0,-10},{10,0,10},{-10,0,10});
    quad(w,{-10,0,2},{10,0,2},{10,4,2},{-10,4,2});
    Bvh b;std::string err;check(b.build(w,err),"BVH");
    CharacterController p;check(p.reset({}, {0,.002f,0}),"spawn");
    CameraState state;CameraResult result;
    auto frame=[&](CharacterInput input){
        CharacterReport report;
        check(p.advance(b,input,characterTick,&report)&&!report.stuck,"character");
        auto anchor=p.state().feet;anchor[1]+=1.6f;
        auto desired=anchor;desired[2]+=3;
        check(resolveCamera(b,anchor,desired,characterTick,{},state,result),"camera");
        check(!result.anchorBlocked,"anchor");
        std::vector<Contact> hits;
        check(contacts(b,sphere(result.position,.2),hits),"camera contacts");
        for(auto& h:hits)check(h.separation>=-1e-5,"camera penetration");
    };
    frame({});
    check(result.obstructed&&result.distance>1.77&&result.distance<1.79,"initial retract");
    for(int i=0;i<120;++i)frame({0,1});
    check(p.state().grounded&&p.state().feet[2]>1.68&&p.state().feet[2]<1.71,"wall stop");
    check(result.distance<.11,"near wall retract");
    double previous=result.distance;
    for(int i=0;i<180;++i){
        frame({0,-1});
        check(result.distance<=previous+CameraConfig{}.recoverySpeed*characterTick+1e-6,"bounded recovery");
        previous=result.distance;
    }
    check(result.distance>2.99&&!result.obstructed&&p.state().grounded,"full recovery");
    check(p.reset({}, {0,.002f,0}),"reset");state={};frame({});
    check(result.distance>1.77&&result.distance<1.79,"reset camera");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
