// SPDX-License-Identifier: GPL-3.0-or-later
#include "collision/bvh.h"
#include <iostream>
#include <stdexcept>
#include <cmath>
#include <limits>
#include <random>
using namespace retrogiva::collision;
void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
Triangle tri(float x,float y,float z){
    Triangle t;t.vertices={Vec3{x,y,z},Vec3{x+1,y,z},Vec3{x,y,z-1}};return t;
}
CollisionWorld grid(int n){
    CollisionWorld w;w.sources.resize(1);
    for(int z=0;z<n;++z)for(int x=0;x<n;++x)w.triangles.push_back(tri(float(x*2),0,float(z*2)));
    return w;
}
Bvh load(const CollisionWorld&w){Bvh b;std::string e;if(!b.build(w,e))throw std::runtime_error(e);return b;}
void structure(){
    auto w=grid(32);auto b=load(w);check(b.triangleCount()==1024&&b.nodeCount()==255,"balanced hierarchy");
    w.triangles.clear();check(b.triangle(1023)!=nullptr&&b.triangle(1024)==nullptr,"owned immutable snapshot");
    std::vector<size_t> ids;QueryStats s;
    check(b.overlap({{0,0,-1},{1,0,0}},ids,&s)&&ids==std::vector<size_t>{0},"inclusive box");
    check(s.testedTriangles<64&&s.visitedNodes<64,"spatial pruning");
    check(b.overlap({{-1,-1,-2},{100,1,100}},ids)&&ids.size()==1024&&ids.front()==0&&ids.back()==1023,"sorted full result");
}
void rays(){
    auto w=grid(1);w.triangles.push_back(tri(0,-2,0));auto b=load(w);std::optional<RayHit> h;
    check(b.raycast({.25f,3,-.25f},{0,-8,0},3,h)&&h&&h->triangle==0&&h->distance==3,"nearest endpoint");
    check(h->normal==Vec3{0,1,0}&&h->position==Vec3{.25f,0,-.25f}&&h->source==0,"hit details");
    check(h->barycentric==std::array<double,3>{.5,.25,.25},"barycentric");
    check(b.raycast({.25f,-3,-.25f},{0,1,0},4,h)&&h&&h->triangle==1&&h->normal==Vec3{0,-1,0},"two sided nearest");
    check(b.raycast({.25f,3,-.25f},{0,-1,0},2.9,h)&&!h,"finite miss");
    check(b.segment({0,1,0},{0,0,0},h)&&h&&h->distance==1,"vertex endpoint");
    check(b.segment({.5f,0,-.5f},{.5f,1,-.5f},h)&&h&&h->distance==0,"start on edge");
    check(b.raycast({.25f,0,-.25f},{1,0,0},2,h)&&!h,"coplanar miss");
}
void ties(){
    CollisionWorld w;w.sources.resize(1);for(int i=0;i<65;++i)w.triangles.push_back(tri(0,0,0));
    auto b=load(w);std::optional<RayHit> h;check(b.raycast({.25f,1,-.25f},{0,-1,0},1,h)&&h&&h->triangle==0,"equal centroids and hits");
    check(b.nodeCount()>1,"coincident centroid split");
}
void invalid(){
    Bvh b;std::string e;std::optional<RayHit> h;std::vector<size_t> ids;QueryStats stats;
    check(b.build({},e)&&b.nodeCount()==0,"empty");
    check(b.raycast({0,0,0},{0,-1,0},1,h,&stats)&&!h&&stats.visitedNodes==0,"empty ray");
    check(!b.raycast({0,0,0},{0,0,0},1,h),"zero direction");
    check(!b.raycast({0,0,0},{0,1,0},-1,h),"negative distance");
    check(!b.raycast({0,0,0},{0,1,0},std::numeric_limits<double>::infinity(),h),"infinite distance");
    check(!b.segment({0,0,0},{0,0,0},h),"zero segment");
    check(!b.overlap({{1,0,0},{0,0,0}},ids)&&ids.empty(),"invalid AABB");
    auto w=grid(1);check(b.build(w,e),"valid build");
    w.triangles[0].source=4;check(!b.build(w,e)&&!e.empty()&&b.triangleCount()==0,"transactional source rejection");
    w=grid(1);w.triangles[0].vertices[1]=w.triangles[0].vertices[0];
    check(!b.build(w,e)&&b.nodeCount()==0,"degenerate rejection");
}
void oracle(){
    // Independent analytical oracle for horizontal right triangles on a grid.
    auto w=grid(32);auto b=load(w);std::mt19937 rng(42);std::uniform_real_distribution<float> pos(-2,65);
    std::optional<RayHit> h;std::vector<size_t> ids,expected;QueryStats stats;
    for(int sample=0;sample<500;++sample){
        float x=pos(rng),z=pos(rng);size_t best=w.triangles.size();
        for(size_t k=0;k<w.triangles.size();++k){
            const auto& a=w.triangles[k].vertices[0];double u=double(x)-a[0],v=double(a[2])-z;
            if(u>=0&&v>=0&&u+v<=1){best=k;break;}
        }
        check(b.raycast({x,2,z},{0,-1,0},3,h,&stats),"valid random ray");
        check(bool(h)==(best<w.triangles.size()),"oracle hit");
        if(h)check(h->triangle==best&&h->distance==2,"oracle nearest");
        check(stats.testedTriangles<64,"ray pruning");
        Bounds q{{x-2,-1,z-2},{x+2,1,z+2}};expected.clear();
        for(size_t k=0;k<w.triangles.size();++k){
            const auto& a=w.triangles[k].vertices[0];
            if(a[0]+1>=q.minimum[0]&&a[0]<=q.maximum[0]&&a[2]>=q.minimum[2]&&a[2]-1<=q.maximum[2])expected.push_back(k);
        }
        check(b.overlap(q,ids)&&ids==expected,"brute force box oracle");
    }
}
void oblique(){
    CollisionWorld w;w.sources.resize(1);Triangle t;t.vertices={Vec3{0,0,0},Vec3{1,0,0},Vec3{0,1,1}};w.triangles.push_back(t);
    auto b=load(w);std::optional<RayHit> h;
    check(b.segment({.25f,.25f,2},{.25f,.25f,-2},h)&&h&&std::abs(h->distance-1.75)<1e-10,"oblique plane");
    check(std::abs(h->normal[2]-.70710678)<1e-6&&h->normal[1]<0,"oblique normal");
}
int main(int argc,char**argv){try{if(argc!=2)return 2;std::string_view t=argv[1];if(t=="structure")structure();else if(t=="rays")rays();else if(t=="ties")ties();else if(t=="invalid")invalid();else if(t=="oracle")oracle();else if(t=="oblique")oblique();else return 2;return 0;}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
