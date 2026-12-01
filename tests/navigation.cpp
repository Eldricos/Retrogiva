// SPDX-License-Identifier: GPL-3.0-or-later
#include "navigation/navmesh.h"
#include <iostream>
#include <stdexcept>
#include <limits>
using namespace retrogiva;
using namespace navigation;
void check(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
int main(){try{
    assets::StaticScene s;
    auto add=[&](std::initializer_list<Vec3> points,std::initializer_list<uint32_t> indices,const char* id,float x=0){
        assets::StaticPrimitive p;
        for(auto point:points){reluva::gfx::Vertex v{};for(int j=0;j<3;++j)v.pos[j]=point[j];p.vertices.push_back(v);}
        p.indices=indices;assets::StaticMesh m;m.primitives.push_back(p);
        assets::SceneNode n;n.active=true;n.mesh=int(s.geometry.meshes.size());n.world=reluva::gfx::identity();n.world[12]=x;
        n.metadata.kind=assets::ObjectKind::navigation;n.metadata.version=1;n.metadata.id=id;
        s.geometry.meshes.push_back(m);s.nodes.push_back(n);
    };
    add({{0,0,0},{1,0,0},{1,0,1},{0,0,1}},{0,1,2,0,2,3},"a");
    add({{0,0,0},{1,0,0},{1,0,1},{0,0,1}},{0,1,2,0,2,3},"b",1);
    add({{0,2,0},{1,2,0},{1,2,1},{0,2,1}},{0,1,2,0,2,3},"upper");
    NavMesh nav;std::string error;
    check(nav.build(s,error)&&nav.triangles().size()==6&&nav.links()==4&&nav.components()==2&&nav.sources()==3,"connectivity");
    std::optional<Location> loc;
    check(nav.locate({.25f,1.9f,.25f},.3,loc)&&loc&&loc->point[1]==2,"stacked nearest");
    check(nav.locate({1.5f,.1f,.5f},.2,loc)&&loc&&loc->component==1,"cross-node link");
    check(nav.locate({3,0,0},1,loc)&&!loc,"outside");
    check(nav.locate({.5f,1,.5f},.5,loc)&&!loc,"vertical limit");
    check(!nav.locate({0,0,0},-1,loc)&&!loc,"invalid query");
    add({{0,0,0},{1,0,0},{1,0,1}},{0,1,2},"duplicate");
    check(!nav.build(s,error)&&nav.triangles().size()==6,"duplicate transactional");
    s.nodes.back().active=false;
    check(nav.build(s,error)&&nav.triangles().size()==6,"inactive");
    add({{0,0,0},{1,0,0},{1,3,1}},{0,1,2},"steep",10);
    check(!nav.build(s,error),"steep");
    s.nodes.back().active=false;
    add({{0,0,0},{.0001f,0,0},{0,0,1}},{0,1,2},"collapsed",10);
    check(!nav.build(s,error),"weld collapse");
    s.nodes.back().active=false;
    add({{0,0,0},{1,0,0},{0,0,-1}},{0,1,2},"third",1);
    // Existing edge from x=1 to x=2 is boundary; add a second triangle below it,
    // then another on same side to make three incidents.
    check(nav.build(s,error),"boundary extension");
    add({{0,0,0},{1,0,0},{.5f,0,-2}},{0,1,2},"nonmanifold",1);
    check(!nav.build(s,error),"nonmanifold");
    assets::StaticScene empty;check(nav.build(empty,error)&&nav.triangles().empty()&&!nav.components(),"empty");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
