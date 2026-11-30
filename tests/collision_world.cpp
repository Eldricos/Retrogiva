// SPDX-License-Identifier: GPL-3.0-or-later
#include "collision/collision_world.h"
#include <iostream>
#include <stdexcept>
#include <cmath>
#include <limits>
using namespace retrogiva;
using namespace reluva::gfx;
void check(bool v,const char *m){if(!v)throw std::runtime_error(m);}
assets::StaticScene fixture(){
    assets::StaticScene s;assets::StaticPrimitive p;
    p.vertices.resize(4);
    const Vec3 points[]={{0,0,0},{2,0,0},{2,0,-2},{0,0,-2}};
    for(size_t i=0;i<4;++i)for(int j=0;j<3;++j)p.vertices[i].pos[j]=points[i][j];
    p.indices={0,1,2,0,2,3};s.geometry.meshes.push_back({"floor",{p}});
    s.nodes.resize(4);
    for(size_t k=0;k<s.nodes.size();++k){
        auto &n=s.nodes[k];n.active=true;n.mesh=0;n.world=identity();n.metadata.version=1;n.metadata.id="node"+std::to_string(k);
    }
    s.nodes[0].metadata.kind=assets::ObjectKind::collision;s.nodes[0].metadata.visible=false;s.nodes[0].metadata.room="hall";
    s.nodes[1].metadata.kind=assets::ObjectKind::render;
    s.nodes[2].metadata.kind=assets::ObjectKind::collision;s.nodes[2].active=false;
    s.nodes[3].metadata.kind=assets::ObjectKind::portal;
    s.renderInstances={1};return s;
}
collision::CollisionWorld load(const assets::StaticScene &s){
    collision::CollisionWorld w;std::string e;if(!collision::build(s,w,e))throw std::runtime_error(e);return w;
}
void extraction(){
    auto s=fixture();auto w=load(s);
    check(w.sources.size()==1&&w.triangles.size()==2&&w.hasBounds,"explicit active helpers");
    check(w.sources[0].node==0&&w.sources[0].room=="hall"&&w.sources[0].firstTriangle==0&&w.sources[0].triangleCount==2,"provenance");
    check(w.bounds.minimum==Vec3{0,0,-2}&&w.bounds.maximum==Vec3{2,0,0},"world bounds");
    check(w.triangles[0].normal==Vec3{0,1,0}&&w.triangles[1].triangle==1,"geometric normal and index");
    s.nodes[0].metadata.visible=true;check(load(s).triangles.size()==2,"visibility independent");
}
void transforms(){
    auto s=fixture();s.nodes[2].active=true;s.nodes[2].world[0]=-2;s.nodes[2].world[5]=3;s.nodes[2].world[10]=.5f;s.nodes[2].world[12]=10;s.nodes[2].world[13]=2;
    auto w=load(s);check(w.sources.size()==2&&w.triangles.size()==4,"shared instances expanded");
    check(w.sources[1].firstTriangle==2&&w.triangles[2].source==1,"source ranges");
    check(w.sources[1].bounds.minimum==Vec3{6,2,-1}&&w.sources[1].bounds.maximum==Vec3{10,2,0},"mirrored scaled bounds");
    check(w.triangles[2].normal==Vec3{0,1,0},"mirrored normal");
    // Rotate floor around X by 90 degrees: +Y normal becomes +Z.
    s.nodes[0].world=identity();s.nodes[0].world[5]=0;s.nodes[0].world[6]=1;s.nodes[0].world[9]=-1;s.nodes[0].world[10]=0;
    check(load(s).triangles[0].normal==Vec3{0,0,1},"rotated normal");
}
void empty(){
    auto s=fixture();s.nodes[0].active=false;auto w=load(s);
    check(w.sources.empty()&&w.triangles.empty()&&!w.hasBounds,"empty valid");
}
void invalid(){
    auto s=fixture();auto w=load(s);std::string e;
    auto reject=[&](const assets::StaticScene &bad){check(!collision::build(bad,w,e)&&!e.empty()&&w.sources.empty()&&w.triangles.empty()&&!w.hasBounds,"transactional rejection");};
    auto b=s;b.nodes[0].mesh=-1;reject(b);
    b=s;b.nodes[0].world[0]=0;reject(b);
    b=s;b.nodes[0].world[3]=1;reject(b);
    b=s;b.nodes[0].world[12]=std::numeric_limits<float>::infinity();reject(b);
    b=s;b.nodes[0].world[12]=2000000;reject(b);
    b=s;b.geometry.meshes[0].primitives[0].indices[1]=99;reject(b);
    b=s;b.geometry.meshes[0].primitives[0].indices[1]=0;reject(b);
    b=s;b.geometry.meshes[0].primitives[0].indices.pop_back();reject(b);
    b=s;b.nodes[2].active=true;b.nodes[2].metadata.id=b.nodes[0].metadata.id;reject(b);
    b=s;b.nodes[0].metadata.version=0;reject(b);
    b=s;b.geometry.meshes[0].primitives[0].vertices[0].pos[0]=std::numeric_limits<float>::quiet_NaN();reject(b);
    check(collision::build(s,w,e)&&e.empty()&&w.triangles.size()==2,"valid retry");
}
void budget(){
    auto s=fixture();auto &p=s.geometry.meshes[0].primitives[0];p.indices.resize(3000003,0);
    collision::CollisionWorld w;std::string e;
    check(!collision::build(s,w,e)&&e.find("budget")!=std::string::npos&&w.triangles.empty(),"budget preflight");
}
int main(int argc,char **argv){try{if(argc!=2)return 2;std::string_view t=argv[1];if(t=="extraction")extraction();else if(t=="transforms")transforms();else if(t=="empty")empty();else if(t=="invalid")invalid();else if(t=="budget")budget();else return 2;return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
