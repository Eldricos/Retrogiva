// SPDX-License-Identifier: GPL-3.0-or-later
#include "collision/character.h"
#include <iostream>
#include <stdexcept>
#include <cmath>
#include <limits>
using namespace retrogiva::collision;
void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
bool near(double a,double b,double e=.006){return std::abs(a-b)<e;}
Triangle tri(Vec3 a,Vec3 b,Vec3 c){Triangle t;t.vertices={a,b,c};return t;}
void quad(std::vector<Triangle>& t,Vec3 a,Vec3 b,Vec3 c,Vec3 d){t.push_back(tri(a,b,c));t.push_back(tri(a,c,d));}
void floor(std::vector<Triangle>& t,float x=20){quad(t,{-20,0,-20},{x,0,-20},{x,0,20},{-20,0,20});}
void wall(std::vector<Triangle>& t,float x){quad(t,{x,0,-20},{x,4,-20},{x,4,20},{x,0,20});}
Bvh tree(std::vector<Triangle> t){CollisionWorld w;w.sources.resize(1);w.triangles=std::move(t);Bvh b;std::string e;if(!b.build(w,e))throw std::runtime_error(e);return b;}
CharacterController player(Vec3 p,CharacterConfig c={}){CharacterController x;check(x.reset(c,p),"reset");return x;}
void run(CharacterController& p,const Bvh& b,CharacterInput i,int frames=120,double dt=1./120.){
    for(int k=0;k<frames;++k){CharacterReport r;check(p.advance(b,i,dt,&r)&&!r.stuck,"simulation");}
}
void falling(){
    std::vector<Triangle> t;floor(t);auto b=tree(t);auto p=player({0,3,0});
    run(p,b,{},240);check(p.state().grounded&&near(p.state().feet[1],.002)&&p.state().verticalVelocity==0,"land");
    auto y=p.state().feet[1];run(p,b,{},600);check(near(p.state().feet[1],y,1e-5)&&p.state().grounded,"stable rest");
    check(near(p.state().feet[1],.002,1e-5),"preserve skin clearance at rest");
    auto supported=player({0,.002f,0});
    run(supported,b,{},240);
    check(near(supported.state().feet[1],.002,1e-5)&&supported.state().verticalVelocity==0,"no grounded gravity drift");
}
void walking(){
    std::vector<Triangle> t;floor(t);auto b=tree(t);auto p=player({0,.002f,0});
    run(p,b,{1,0});check(near(p.state().feet[0],3.5)&&p.state().grounded,"walk");
    auto q=player({0,.002f,0});run(q,b,{1,1});
    check(near(std::hypot(q.state().feet[0],q.state().feet[2]),3.5),"normalized diagonal");
}
void sliding(){
    std::vector<Triangle> t;floor(t);wall(t,1);auto b=tree(t);auto p=player({0,.002f,0});
    run(p,b,{1,1},240);
    check(p.state().feet[0]>.69&&p.state().feet[0]<.701&&p.state().feet[2]>4.8&&p.state().grounded,"wall slide");
    run(p,b,{-1,0},60);check(p.state().feet[0]<-.9,"leave wall");
}
void corner(){
    std::vector<Triangle> t;floor(t);wall(t,1);quad(t,{-20,0,1},{20,0,1},{20,4,1},{-20,4,1});
    auto b=tree(t);auto p=player({0,.002f,0});run(p,b,{1,1},240);
    check(p.state().feet[0]>.69&&p.state().feet[0]<.701&&p.state().feet[2]>.69&&p.state().feet[2]<.701,"corner stop");
}
void ledge(){
    std::vector<Triangle> t;floor(t,1);auto b=tree(t);auto p=player({0,.002f,0});
    run(p,b,{1,0},120);check(p.state().feet[0]>3&&!p.state().grounded&&p.state().feet[1]<-1,"fall off edge");
}
void recovery(){
    std::vector<Triangle> t;floor(t);auto b=tree(t);auto p=player({0,-.05f,0});CharacterReport r;
    check(p.advance(b,{},characterTick,&r)&&r.recovered&&!r.stuck&&p.state().grounded&&near(p.state().feet[1],.002),"recover shallow overlap");
    auto q=player({0,-.25f,0});auto old=q.state().feet;
    check(q.advance(b,{},characterTick,&r)&&r.stuck&&q.state().feet==old,"bounded rollback");
}
void ceiling(){
    std::vector<Triangle> t;quad(t,{-5,2,-5},{5,2,-5},{5,2,5},{-5,2,5});auto b=tree(t);
    CharacterConfig c;CharacterState s;s.feet={0,.1f,0};s.verticalVelocity=30;
    check(tick(b,c,s,{}),"ceiling tick");check(s.feet[1]<.201&&s.verticalVelocity==0&&!s.grounded,"ceiling stops ascent");
}
void timestep(){
    std::vector<Triangle> t;floor(t);auto b=tree(t);auto a=player({0,1,0}),p=a,q=a;
    run(a,b,{.5f,.25f},240,1./120.);run(p,b,{.5f,.25f},60,1./30.);run(q,b,{.5f,.25f},288,1./144.);
    check(a.state().feet==p.state().feet&&a.state().feet==q.state().feet&&a.state().grounded,"frame partition determinism");
}
void stairsGeometry(std::vector<Triangle>& t,float height,bool ceiling=false){
    floor(t,0);
    quad(t,{0,0,-5},{0,height,-5},{0,height,5},{0,0,5});
    quad(t,{0,height,-5},{10,height,-5},{10,height,5},{0,height,5});
    if(ceiling)quad(t,{-5,1.85f,-5},{5,1.85f,-5},{5,1.85f,5},{-5,1.85f,5});
}
void stairs(){
    std::vector<Triangle> t;stairsGeometry(t,.18f);auto b=tree(t);auto p=player({-1,.002f,0});
    unsigned steps=0;
    for(int i=0;i<120;++i){CharacterReport r;check(p.advance(b,{1,0},characterTick,&r)&&!r.stuck,"step simulation");steps+=r.steps;}
    check(steps>0&&p.state().feet[0]>2&&near(p.state().feet[1],.182)&&p.state().grounded,"climb 18cm step");
    run(p,b,{-1,0},120);check(p.state().feet[0]<-.7&&near(p.state().feet[1],.002)&&p.state().grounded,"descend step");
}
void tallStep(){
    std::vector<Triangle> t;stairsGeometry(t,.4f);auto b=tree(t);auto p=player({-1,.002f,0});
    run(p,b,{1,0});check(p.state().feet[0]<-.25&&near(p.state().feet[1],.002),"reject tall step");
}
void stepClearance(){
    std::vector<Triangle> t;stairsGeometry(t,.18f,true);auto b=tree(t);auto p=player({-1,.002f,0});
    run(p,b,{1,0});check(p.state().feet[0]<-.2&&near(p.state().feet[1],.002),"reject low ceiling step");
}
void disabledStep(){
    std::vector<Triangle> t;stairsGeometry(t,.18f);auto b=tree(t);CharacterConfig c;c.stepHeight=0;
    auto p=player({-1,.002f,0},c);run(p,b,{1,0});
    check(p.state().feet[0]<-.2&&near(p.state().feet[1],.002),"step disabled");
}
void rampGeometry(std::vector<Triangle>& t,float rise){
    floor(t,0);quad(t,{0,0,-5},{4,rise,-5},{4,rise,5},{0,0,5});
    quad(t,{4,rise,-5},{10,rise,-5},{10,rise,5},{4,rise,5});
}
void ramps(){
    std::vector<Triangle> t;rampGeometry(t,2);auto b=tree(t);auto p=player({-1,.002f,0});
    run(p,b,{1,0},240);check(p.state().feet[0]>5&&near(p.state().feet[1],2.002)&&p.state().grounded,"walk uphill");
    run(p,b,{-1,0},240);check(p.state().feet[0]<-.5&&near(p.state().feet[1],.002)&&p.state().grounded,"walk downhill");
}
void steep(){
    std::vector<Triangle> t;rampGeometry(t,8);auto b=tree(t);auto p=player({-1,.002f,0});
    run(p,b,{1,0},240);check(p.state().feet[0]<.1&&p.state().feet[1]<.05,"reject steep slope");
}
void invalid(){
    Bvh b;CharacterController p;CharacterConfig c;c.height=.1;check(!p.reset(c,{}),"bad config");
    c={};c.stepHeight=.7;check(!p.reset(c,{}),"invalid step height");
    c={};c.stepDown=-.1;check(!p.reset(c,{}),"invalid step down");
    check(p.reset({},{}),"valid config");auto old=p.state().feet;CharacterReport r;
    check(!p.advance(b,{},.251,&r)&&p.state().feet==old&&r.ticks==0,"invalid interval");
    check(!p.advance(b,{std::numeric_limits<float>::quiet_NaN(),0},.1),"invalid input");
    check(p.advance(b,{},.001,&r)&&r.ticks==0,"fractional tick");
    check(p.advance(b,{},.25,&r)&&r.ticks==30,"bounded catchup");
}
int main(int argc,char**argv){try{if(argc!=2)return 2;std::string_view t=argv[1];if(t=="falling")falling();else if(t=="walking")walking();else if(t=="sliding")sliding();else if(t=="corner")corner();else if(t=="ledge")ledge();else if(t=="recovery")recovery();else if(t=="ceiling")ceiling();else if(t=="timestep")timestep();else if(t=="stairs")stairs();else if(t=="tallStep")tallStep();else if(t=="stepClearance")stepClearance();else if(t=="disabledStep")disabledStep();else if(t=="ramps")ramps();else if(t=="steep")steep();else if(t=="invalid")invalid();else return 2;return 0;}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
