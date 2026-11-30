// SPDX-License-Identifier: GPL-3.0-or-later
#include "collision/sweep.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <limits>
using namespace retrogiva::collision;
void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
bool near(double a,double b,double e=2e-6){return std::abs(a-b)<=e;}
Triangle tri(Vec3 a,Vec3 b,Vec3 c){Triangle t;t.vertices={a,b,c};return t;}
Bvh tree(std::vector<Triangle> ts){CollisionWorld w;w.sources.resize(1);w.triangles=std::move(ts);Bvh b;std::string e;if(!b.build(w,e))throw std::runtime_error(e);return b;}
Bvh floor(){return tree({tri({-10,0,-10},{10,0,10},{10,0,-10}),tri({-10,0,-10},{-10,0,10},{10,0,10})});}
void spheres(){
    auto b=floor();std::optional<SweepHit> h;
    check(sweep(b,sphere({0,2,0},.5),{0,-4,0},h)&&h&&near(h->fraction,.375),"floor sweep");
    check(near(h->normal[1],1)&&near(h->point[1],0)&&near(h->axisPoint[1],.5),"floor witnesses");
    check(sweep(b,sphere({0,-2,0},.5),{0,4,0},h)&&h&&near(h->fraction,.375)&&near(h->normal[1],-1),"two sided");
    check(sweep(b,sphere({0,2,0},.5),{0,-1,0},h)&&!h,"finite miss");
}
void capsule(){
    auto b=tree({tri({0,.8f,-.4f},{0,1.2f,-.4f},{0,1,.4f})});
    std::optional<SweepHit> h;Capsule c{{-2,.3f,0},{-2,1.7f,0},.3};
    check(sweep(b,c,{4,0,0},h)&&h&&near(h->fraction,.425)&&near(h->normal[0],-1),"middle of axis wall");
    std::vector<Contact> out;c.a[0]=c.b[0]=-.2f;
    check(contacts(b,c,out)&&out.size()==1&&near(out[0].separation,-.1),"capsule overlap");
}
void edges(){
    auto b=tree({tri({0,0,0},{2,0,0},{0,0,2})});std::optional<SweepHit> h;
    check(sweep(b,sphere({1,1,-.3f},.5),{0,-2,0},h)&&h&&near(h->fraction,.3,1e-5),"edge impact");
    check(near(h->point[2],0)&&near(h->normal[2],-.6,1e-5),"edge normal");
    check(sweep(b,sphere({-.3f,1,-.3f},.5),{0,-2,0},h)&&h&&near(h->fraction,(1-std::sqrt(.25-.18))/2,1e-5),"vertex impact");
    check(sweep(b,sphere({1,1,-.6f},.5),{0,-2,0},h)&&!h,"edge clearance");
    check(sweep(b,sphere({1,1,-.5f},.5),{0,-2,0},h)&&h&&h->fraction<=.500001&&h->fraction>.499,"grazing");
}
void initial(){
    auto b=floor();std::optional<SweepHit> h;std::vector<Contact> c;
    check(contacts(b,sphere({0,.25f,0},.5),c)&&c.size()==2&&near(c[0].separation,-.25),"penetration");
    check(sweep(b,sphere({0,.25f,0},.5),{0,1,0},h)&&h&&h->initialOverlap&&h->fraction==0,"initial overlap");
    check(sweep(b,sphere({0,.5f,0},.5),{1,0,0},h)&&!h,"resting tangential");
    check(sweep(b,sphere({0,.5f,0},.5),{0,1,0},h)&&!h,"resting separating");
    check(sweep(b,sphere({0,.5f,0},.5),{0,-1,0},h)&&h&&h->fraction==0&&!h->initialOverlap,"resting inward");
    check(sweep(b,sphere({0,.25f,0},.5),{},h)&&h&&h->initialOverlap,"stationary overlap");
    check(sweep(b,sphere({0,.5f,0},.5),{},h)&&!h,"stationary touching");
    check(contacts(b,{{0,-2,0},{0,2,0},.2},c)&&!c.empty()&&near(c[0].separation,-.2),"axis face crossing");
}
void fast(){
    auto b=floor();std::optional<SweepHit> h;
    check(sweep(b,sphere({0,10000,0},.1),{0,-20000,0},h)&&h&&near(h->fraction,.499995,1e-9),"high speed sphere");
    check(sweep(b,{{0,10000,0},{0,10001,0},.25},{0,-20000,0},h)&&h&&near(h->fraction,.4999875,1e-9),"high speed capsule");
}
void nearest(){
    auto b=tree({tri({-5,-2,-5},{5,-2,5},{5,-2,-5}),tri({-5,0,-5},{5,0,5},{5,0,-5}),tri({-5,0,-5},{5,0,5},{5,0,-5})});
    std::optional<SweepHit> h;SweepStats s;
    check(sweep(b,sphere({0,2,0},.25),{0,-5,0},h,&s)&&h&&h->triangle==1&&near(h->fraction,.35),"nearest deterministic tie");
    check(s.candidates==3&&s.iterations>=3,"statistics");
}
void invalid(){
    Bvh b;std::optional<SweepHit> h;std::vector<Contact> c;SweepStats s;
    check(sweep(b,sphere({0,0,0},.2),{1,0,0},h,&s)&&!h&&s.candidates==0,"empty");
    check(!sweep(b,sphere({0,0,0},0),{1,0,0},h),"zero radius");
    check(!contacts(b,sphere({0,0,0},-1),c),"negative radius");
    check(!sweep(b,sphere({0,0,0},.2),{std::numeric_limits<float>::infinity(),0,0},h),"infinite motion");
    check(!sweep(b,sphere({999999,0,0},.2),{2,0,0},h),"outside range");
}
void pruning(){
    std::vector<Triangle> ts;for(int x=0;x<1024;++x){float a=float(x*4);ts.push_back(tri({a,0,0},{a+1,0,1},{a+1,0,0}));}
    auto b=tree(std::move(ts));std::optional<SweepHit> h;SweepStats s;
    check(sweep(b,sphere({.75f,2,.25f},.2),{0,-4,0},h,&s)&&h&&h->triangle==0,"localized hit");
    check(s.candidates==1&&s.broadPhase.testedTriangles<64,"BVH candidate pruning");
}
int main(int argc,char**argv){try{if(argc!=2)return 2;std::string_view t=argv[1];if(t=="spheres")spheres();else if(t=="capsule")capsule();else if(t=="edges")edges();else if(t=="initial")initial();else if(t=="fast")fast();else if(t=="nearest")nearest();else if(t=="invalid")invalid();else if(t=="pruning")pruning();else return 2;return 0;}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
