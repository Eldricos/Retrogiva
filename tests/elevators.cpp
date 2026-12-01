// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/doors.h"
#include <iostream>
#include <stdexcept>
#include <cmath>
using namespace retrogiva::game;
using namespace retrogiva::collision;
using namespace retrogiva::assets;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
SceneNode node(ObjectKind kind,const char* id,int mesh=-1){
    SceneNode n;n.active=true;n.metadata.version=1;n.metadata.kind=kind;n.metadata.id=id;n.mesh=mesh;n.world=reluva::gfx::identity();return n;
}
StaticMesh plane(){
    StaticPrimitive p;
    for(auto q:std::vector<Position>{{-1,0,-1},{1,0,-1},{1,0,1},{-1,0,1},{-1,-.15f,-1},{1,-.15f,-1},{1,-.15f,1},{-1,-.15f,1}}){
        reluva::gfx::Vertex v{};for(int i=0;i<3;++i)v.pos[i]=q[i];p.vertices.push_back(v);
    }
    p.indices={0,2,1,0,3,2,4,5,6,4,6,7};
    StaticMesh m;m.primitives.push_back(p);return m;
}
int main(){try{
    StaticScene scene;scene.geometry.meshes.push_back(plane());
    scene.nodes={node(ObjectKind::player_spawn,"spawn"),node(ObjectKind::elevator,"lift",0)};
    scene.nodes[1].world[13]=.15f;
    std::unique_ptr<EntityScene> entities;std::string error;check(importEntities(scene,entities,error),"import");
    Doors mechanisms;Bvh tree;check(mechanisms.initialize(scene,*entities,tree,error),"initialize");
    auto lift=entities->registry.find("lift"),actor=entities->registry.find("spawn");
    CharacterController player;check(player.reset({}, {0,.152f,0}),"reset player");
    check(player.advance(tree,{},.02)&&player.state().grounded,"grounded on lift");
    check(mechanisms.request({actor,lift,EntityKind::elevator},entities->registry)==DoorResult::ascending,"raise");
    for(int i=0;i<8;++i){
        check(mechanisms.advanceWithPlayer(.25,player,tree,error),"carry up");
        check(player.advance(tree,{},.25)&&player.state().grounded,"maintain ground");
    }
    check(std::abs(player.state().feet[1]-2.152f)<.005f&&mechanisms.find(lift)->fraction==1,"upper stop");
    check(mechanisms.request({actor,lift,EntityKind::elevator},entities->registry)==DoorResult::descending,"lower");
    for(int i=0;i<8;++i){
        check(mechanisms.advanceWithPlayer(.25,player,tree,error),"carry down");
        check(player.advance(tree,{},.25)&&player.state().grounded,"grounded down");
    }
    check(std::abs(player.state().feet[1]-.152f)<.005f,"lower stop");
    // A ceiling above the rider stops motion before contact.
    scene.nodes.push_back(node(ObjectKind::collision,"ceiling",0));scene.nodes.back().world[13]=2.5f;
    check(mechanisms.initialize(scene,*entities,tree,error),"ceiling init");
    check(mechanisms.request({actor,lift,EntityKind::elevator},entities->registry)==DoorResult::ascending,"raise ceiling");
    for(int i=0;i<8;++i)check(mechanisms.advanceWithPlayer(.25,player,tree,error),"clearance");
    check(mechanisms.find(lift)->blocked&&mechanisms.find(lift)->fraction<1,"ceiling blocks rider");
    check(player.state().feet[1]+player.config().height<2.35f,"no crush");
    check(mechanisms.reset(tree,error)&&mechanisms.find(lift)->fraction==0,"reset lift");
    check(player.reset({}, {3,0,0}),"off platform");
    check(mechanisms.request({actor,lift,EntityKind::elevator},entities->registry)==DoorResult::ascending,"empty lift");
    check(mechanisms.advanceWithPlayer(.25,player,tree,error)&&player.state().feet[1]==0,"no remote carry");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
