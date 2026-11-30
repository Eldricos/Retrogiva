// SPDX-License-Identifier: GPL-3.0-or-later
#include "world/indoor_world.h"
#include <iostream>
#include <limits>
#include <cmath>
#include <algorithm>
#include <stdexcept>
using namespace retrogiva;
using K=assets::ObjectKind;
void check(bool b,const char *m){if(!b)throw std::runtime_error(m);}
assets::StaticScene fixture(){
    assets::StaticScene s;s.geometry.meshes.resize(1);s.nodes.resize(8);
    assets::StaticPrimitive p;p.minimum={0,0,0};p.maximum={1,2,3};s.geometry.meshes[0].primitives.push_back(p);
    auto tag=[&](size_t i,K kind,const char *id,int mesh,bool visible,const char *room="",int roomNode=-1){
        auto &n=s.nodes[i];n.active=true;n.mesh=mesh;n.metadata.version=1;n.metadata.kind=kind;n.metadata.id=id;n.metadata.visible=visible;n.metadata.room=room;n.metadata.roomNode=roomNode;
        n.world=reluva::gfx::identity();n.world[12]=float(i);
        if(mesh>=0){n.hasBounds=true;n.minimum={float(i),0,0};n.maximum={float(i)+1,2,3};}
        s.objects.push_back(i);if(mesh>=0&&visible)s.renderInstances.push_back(i);
    };
    tag(0,K::room,"a",0,false);tag(1,K::room,"b",0,false);
    tag(2,K::render,"wall",0,true,"a",0);
    tag(3,K::door,"door",0,true,"b",1);
    tag(4,K::player_spawn,"spawn",-1,false,"a",0);
    tag(5,K::portal,"portal",1,false,"a",0);s.nodes[5].metadata.roomTo="b";s.nodes[5].metadata.roomToNode=1;
    s.nodes[5].world=reluva::gfx::identity();
    assets::StaticPrimitive face;face.vertices.resize(4);
    float coords[4][3]={{1,.2f,.2f},{1,1.8f,.2f},{1,1.8f,2.8f},{1,.2f,2.8f}};
    for(int i=0;i<4;++i)for(int j=0;j<3;++j)face.vertices[i].pos[j]=coords[i][j];
    face.indices={0,1,2,0,2,3};s.geometry.meshes.push_back({"portal",{face}});
    s.nodes[6].active=true;s.nodes[6].mesh=0;s.renderInstances.push_back(6);
    s.nodes[7].metadata.version=1;s.nodes[7].metadata.kind=K::room;s.nodes[7].metadata.id="a"; // inactive
    return s;
}
world::IndoorWorld load(const assets::StaticScene &s){world::IndoorWorld w;std::string e;if(!world::build(s,w,e))throw std::runtime_error(e);return w;}
void indexing(){
    auto s=fixture();std::swap(s.objects[0],s.objects[1]);auto w=load(s);
    check(w.rooms.size()==2&&w.find("a")==1&&w.find("b")==2&&w.find("missing")==0&&!w.find(world::RoomId(0))&&!w.find(world::RoomId(3)),"room IDs");
    check(w.find(world::RoomId(1))->node==0&&w.rooms[1].minimum[0]==1,"source bounds");
    check(w.nodeRooms==std::vector<world::RoomId>{1,2,1,2,1,1,0,0},"node map");
    check(w.rooms[0].objects==std::vector<size_t>{0,2,4,5}&&w.rooms[0].renderNodes==std::vector<size_t>{2},"room members");
    check(w.rooms[1].renderNodes==std::vector<size_t>{3}&&w.portalNodes==std::vector<size_t>{5},"door and portal");
}
void fallback(){
    auto s=fixture();auto w=load(s);check(w.unassignedRenderNodes==std::vector<size_t>{6},"untagged geometry retained");
    s.nodes[2].metadata.room.clear();s.nodes[2].metadata.roomNode=-1;w=load(s);
    check(w.unassignedObjects==std::vector<size_t>{2}&&w.unassignedRenderNodes==std::vector<size_t>{2,6},"explicit unassigned");
    assets::StaticScene empty;empty.geometry.meshes.resize(1);empty.nodes.resize(1);empty.nodes[0].active=true;empty.nodes[0].mesh=0;empty.renderInstances={0};
    w=load(empty);check(w.rooms.empty()&&w.unassignedRenderNodes==std::vector<size_t>{0},"roomless scene");
}
void rejected(){
    auto reject=[](assets::StaticScene s){world::IndoorWorld w;w.rooms.resize(1);std::string e;check(!world::build(s,w,e)&&w.rooms.empty()&&!e.empty(),"reject");};
    auto s=fixture();s.nodes[1].metadata.id="a";reject(s);
    s=fixture();s.nodes[0].hasBounds=false;reject(s);
    s=fixture();s.nodes[0].minimum[0]=std::numeric_limits<float>::infinity();reject(s);
    s=fixture();s.nodes[2].metadata.roomNode=1;reject(s);
    s=fixture();s.nodes[2].metadata.roomNode=3;reject(s);
    s=fixture();s.objects.push_back(0);reject(s);
    s=fixture();s.renderInstances.push_back(0);reject(s);
    s=fixture();s.renderInstances.push_back(99);reject(s);
}
void containment(){
    auto w=load(fixture());
    check(w.locate({.5f,1,1})==1&&w.locate({1.5f,1,1})==2,"inside");
    check(w.locate({-1,1,1})==0&&w.locate({.5f,3,1})==0,"outside");
    check(w.locate({0,0,0})==1&&w.locate({1,1,1})==1,"inclusive boundary");
    check(w.locate({std::numeric_limits<float>::quiet_NaN(),0,0})==0,"nonfinite point");
    check(w.locate({.5f,1,1},0,-1)==0,"invalid tolerance");
}
void removePortal(assets::StaticScene &s){s.nodes[5].active=false;s.objects.erase(std::remove(s.objects.begin(),s.objects.end(),5),s.objects.end());}
void transformed(){
    auto s=fixture();removePortal(s);auto &n=s.nodes[0];auto &m=n.world;
    // Rotate about Y by 45 degrees with reflection, nonuniform scaling.
    float q=std::sqrt(.5f);
    m[0]=-2*q;m[2]=2*q;m[8]=q;m[10]=q;m[12]=10;m[13]=2;m[14]=5;
    auto w=load(s);
    auto p=reluva::gfx::transformPoint(m,{.5f,1,1.5f});
    check(w.locate(p)==1,"transformed interior");
    p=reluva::gfx::transformPoint(m,{1.2f,1,1.5f});
    check(!w.rooms[0].boundary.contains(p),"transformed exterior");
    p=reluva::gfx::transformPoint(m,{1.005f,1,1.5f});
    check(w.locate(p,1,.02)==1&&w.locate(p)==0,"world tolerance");
    m[4]=.5f;w=load(s);p=reluva::gfx::transformPoint(m,{.5f,1,1.5f});
    check(w.locate(p)==1,"shear");
}
void overlap(){
    auto s=fixture();removePortal(s);s.nodes[1].world=reluva::gfx::identity();auto w=load(s);
    check(w.locate({.5f,1,1})==1&&w.locate({.5f,1,1},2)==2,"tie and previous");
    s.nodes[1].world[0]=.5f;w=load(s);
    check(w.locate({.25f,1,1})==2&&w.locate({.25f,1,1},1)==1,"smallest volume");
    w=load(fixture());
    check(w.locate({1.01f,1,1},1)==1&&w.locate({1.03f,1,1},1)==2,"exit hysteresis");
    check(w.locate({1.01f,1,1})==2&&w.locate({1.01f,1,1},99)==2,"strict entry");
}
void invalidVolume(){
    auto reject=[](assets::StaticScene s){world::IndoorWorld w;std::string e;check(!world::build(s,w,e)&&w.rooms.empty(),"bad volume");};
    auto s=fixture();s.geometry.meshes[0].primitives.clear();reject(s);
    s=fixture();s.geometry.meshes[0].primitives[0].maximum[1]=0;reject(s);
    s=fixture();s.nodes[0].world[0]=0;reject(s);
    s=fixture();s.nodes[0].world[0]=.0001f;reject(s);
    s=fixture();s.nodes[0].world[3]=1;reject(s);
}
void portals(){
    auto w=load(fixture());auto p=w.portal(world::PortalId(1));
    check(p&&p->polygon.size()==4&&p->from==1&&p->to==2&&p->normal[0]>.99&&std::abs(p->distance-1)<.001,"portal geometry");
    check(w.portal("portal")==1&&w.portal("missing")==0&&p->other(2)==1&&p->other(0)==0,"portal IDs");
    check(w.rooms[0].portals==std::vector<world::PortalId>{1}&&w.rooms[1].portals==w.rooms[0].portals,"adjacency");
    auto s=fixture();auto &face=s.geometry.meshes[1].primitives[0];
    face.indices={2,1,0,3,2,0};w=load(s);check(w.portals[0].normal[0]>.99,"reversed winding");
    // Reverse-wound second triangle is {3,2,0}; replace its vertex 0
    // with a position-identical copy, preserving the original triangle.
    auto seam=face.vertices[0];face.vertices.push_back(seam);face.indices[5]=4;
    w=load(s);check(w.portals[0].polygon.size()==4,"seam weld");
}
void connectivity(){
    auto w=load(fixture());check(w.connected(1)==std::vector<world::RoomId>{1,2}&&w.connected(2)==w.connected(1),"bidirectional");
    check(w.setOpen(1,false)&&w.connected(1)==std::vector<world::RoomId>{1}&&w.connected(2)==std::vector<world::RoomId>{2},"closed");
    check(w.setOpen(1,true)&&w.connected(1).size()==2&&!w.setOpen(99,false)&&w.connected(0).empty(),"reopen");
    auto s=fixture();auto n=s.nodes[5];n.metadata.id="parallel";s.nodes.push_back(n);s.objects.push_back(s.nodes.size()-1);
    w=load(s);w.setOpen(1,false);check(w.connected(1).size()==2,"parallel portal");
}
void invalidPortal(){
    auto reject=[](assets::StaticScene s){world::IndoorWorld w;std::string e;check(!world::build(s,w,e)&&w.rooms.empty()&&!e.empty(),"invalid portal accepted");};
    auto s=fixture();s.nodes[5].metadata.roomToNode=0;reject(s);
    s=fixture();s.geometry.meshes[1].primitives[0].vertices[3].pos[0]+=.1f;reject(s);
    s=fixture();s.geometry.meshes[1].primitives[0].indices={0,0,2};reject(s);
    s=fixture();s.geometry.meshes[1].primitives[0].indices={0,1,2,0,1,2};reject(s);
    s=fixture();s.nodes[5].world[12]=.1f;reject(s);
    s=fixture();auto &p=s.geometry.meshes[1].primitives[0];p.vertices[2].pos[1]=.5f;p.vertices[2].pos[2]=.5f;reject(s);
}
int main(int argc,char **argv){try{if(argc!=2)return 2;std::string_view t=argv[1];if(t=="indexing")indexing();else if(t=="fallback")fallback();else if(t=="rejected")rejected();else if(t=="containment")containment();else if(t=="transformed")transformed();else if(t=="overlap")overlap();else if(t=="invalidVolume")invalidVolume();else if(t=="portals")portals();else if(t=="connectivity")connectivity();else if(t=="invalidPortal")invalidPortal();else return 2;return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
