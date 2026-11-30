// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/entity_scene.h"
#include <iostream>
#include <stdexcept>
#include <cmath>
using namespace retrogiva::game;
using namespace retrogiva::assets;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
SceneNode node(ObjectKind k,const char* id,bool visible=true){
    SceneNode n;n.active=true;n.metadata.version=1;n.metadata.kind=k;n.metadata.id=id;n.metadata.visible=visible;
    n.world=reluva::gfx::identity();return n;
}
int main(){try{
    StaticScene s;
    s.nodes={node(ObjectKind::room,"room"),node(ObjectKind::keycard_reader,"reader"),
        node(ObjectKind::door,"door"),node(ObjectKind::trigger,"trigger",false),
        node(ObjectKind::pickup,"card"),node(ObjectKind::elevator,"lift"),
        node(ObjectKind::player_spawn,"spawn",false),node(ObjectKind::enemy_spawn,"enemy",false),
        node(ObjectKind::render,"decoration"),node(ObjectKind::door,"inactive")};
    s.nodes[9].active=false;
    s.nodes[1].metadata.target="door";s.nodes[1].metadata.targetNode=2;s.nodes[1].metadata.key="red";
    s.nodes[2].metadata.key="red";s.nodes[2].metadata.room="room";s.nodes[2].metadata.roomNode=0;
    s.nodes[3].metadata.target="lift";s.nodes[3].metadata.targetNode=5;
    s.nodes[4].metadata.resource="red";s.nodes[7].metadata.resource="guard";
    // Rotated, reflected and nonuniformly scaled world transform.
    auto& m=s.nodes[2].world;m[0]=0;m[1]=-2;m[4]=-3;m[5]=0;m[10]=4;m[12]=5;
    std::unique_ptr<EntityScene> out;std::string e;
    if(!importEntities(s,out,e))throw std::runtime_error(e);
    check(out->registry.size()==7&&!out->nodeEntities[0]&&!out->nodeEntities[8]&&!out->nodeEntities[9],"selection");
    auto door=out->registry.find("door"),reader=out->registry.find("reader"),trigger=out->registry.find("trigger");
    check(out->binding(reader)->target==door&&out->binding(trigger)->target==out->registry.find("lift"),"forward refs");
    check(out->registry.get(trigger)->spec.enabled&&!out->binding(trigger)->visible,"visibility not activation");
    check(out->binding(door)->roomNode==0&&out->binding(door)->key=="red","room/key");
    auto t=out->registry.get(door)->spec.transform;
    check(t.position[0]==5&&t.scale[0]==-2&&t.scale[1]==3&&t.scale[2]==4,"reflected TRS");
    check(std::abs(std::abs(t.rotation[2])-.70710678f)<1e-5,"rotation");
    check(out->binding(out->registry.find("card"))->resource=="red","resource");
    auto* original=out.get();
    s.nodes[1].metadata.targetNode=9;
    check(!importEntities(s,out,e)&&out.get()==original&&out->registry.alive(door),"rollback inactive");
    s.nodes[1].metadata.targetNode=2;s.nodes[1].metadata.key="blue";
    check(!importEntities(s,out,e)&&out.get()==original,"rollback conflicting key");
    s.nodes[1].metadata.key="red";
    // Add a component parallel to the first basis column to the second.
    // Changing world[4] alone merely changes signed scale in this fixture.
    s.nodes[2].world[5]=1;
    check(!importEntities(s,out,e)&&out.get()==original,"reject shear");
    s.nodes[2].world=reluva::gfx::identity();
    s.nodes[5].metadata.id="door";
    check(!importEntities(s,out,e)&&out.get()==original,"duplicate name");
    s.nodes[5].metadata.id="lift";
    check(out->registry.destroy(door)&&!out->binding(door)&&!out->registry.alive(out->binding(reader)->target),"stale reference");
    check(importEntities(s,out,e)&&out->registry.size()==7,"replace");
    StaticScene empty;check(importEntities(empty,out,e)&&out->registry.size()==0,"empty");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
