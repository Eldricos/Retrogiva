// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/doors.h"
#include <iostream>
#include <stdexcept>
#include <cmath>
using namespace retrogiva::game;
using namespace retrogiva::assets;
using namespace retrogiva::collision;
void check(bool ok,const char* m){if(!ok)throw std::runtime_error(m);}
SceneNode node(ObjectKind k,const char* id){
    SceneNode n;n.active=true;n.metadata.version=1;n.metadata.kind=k;n.metadata.id=id;n.world=reluva::gfx::identity();return n;
}
int main(){try{
    StaticScene scene;scene.nodes={node(ObjectKind::player_spawn,"spawn"),node(ObjectKind::door,"door"),node(ObjectKind::door,"locked")};
    scene.nodes[1].mesh=scene.nodes[2].mesh=0;scene.nodes[1].world[14]=-1;
    scene.nodes[2].world[12]=4;scene.nodes[2].metadata.key="red";
    StaticPrimitive p;
    for(auto pos:std::vector<Position>{{-1,0,0},{1,0,0},{1,2.4f,0},{-1,2.4f,0}}){
        reluva::gfx::Vertex v{};for(int i=0;i<3;++i)v.pos[i]=pos[i];p.vertices.push_back(v);
    }
    p.indices={0,1,2,0,2,3};StaticMesh mesh;mesh.primitives.push_back(p);scene.geometry.meshes.push_back(mesh);
    std::unique_ptr<EntityScene> entities;std::string error;
    check(importEntities(scene,entities,error),"import");
    Doors doors;Bvh tree;check(doors.initialize(scene,*entities,tree,error),"initialize");
    auto actor=entities->registry.find("spawn"),door=entities->registry.find("door"),locked=entities->registry.find("locked");
    std::optional<RayHit> ray;
    check(tree.raycast({0,1,0},{0,0,-1},3,ray)&&ray,"closed ray");
    InteractionConfig cfg;cfg.sources=doors.sources();InteractionTarget target;
    check(selectInteraction(entities->registry,tree,{0,1,0},{0,0,-1},cfg,target)&&target.entity==door,"door self LOS");
    check(doors.request({actor,locked,EntityKind::door},entities->registry)==DoorResult::locked,"locked");
    check(doors.request({actor,door,EntityKind::door},entities->registry)==DoorResult::opening,"open request");
    Capsule away{{0,.3f,0},{0,1.5f,0},.3};
    for(int i=0;i<4;++i)check(doors.advance(.25,away,tree,error),"open");
    check(doors.find(door)->fraction==1&&doors.offsets()[1][1]>2.4f,"open offset");
    check(tree.raycast({0,1,0},{0,0,-1},3,ray)&&!ray,"open ray");
    check(doors.request({actor,door,EntityKind::door},entities->registry)==DoorResult::closing,"close request");
    Capsule inDoor{{0,.3f,-1},{0,1.5f,-1},.3};
    for(int i=0;i<4;++i)check(doors.advance(.25,inDoor,tree,error),"safe close");
    check(doors.find(door)->blocked&&doors.find(door)->fraction>0,"blocked");
    for(int i=0;i<4;++i)check(doors.advance(.25,away,tree,error),"resume");
    check(doors.find(door)->fraction==0&&tree.raycast({0,1,0},{0,0,-1},3,ray)&&ray,"closed again");
    check(doors.request({actor,door,EntityKind::door},entities->registry)==DoorResult::opening,"reopen");
    check(doors.advance(.25,away,tree,error)&&doors.find(door)->fraction==.25,"partial");
    check(doors.request({actor,door,EntityKind::door},entities->registry)==DoorResult::closing,"reverse");
    check(doors.advance(.1,away,tree,error)&&std::abs(doors.find(door)->fraction-.15)<1e-8,"reverse motion");
    check(!doors.advance(-1,away,tree,error),"invalid step");
    check(doors.reset(tree,error)&&doors.find(door)->fraction==0,"reset");
    Capsule touching{{0,.3f,-.7f},{0,1.5f,-.7f},.3};
    check(doors.request({actor,door,EntityKind::door},entities->registry)==DoorResult::opening,"touch open request");
    check(doors.advance(.25,touching,tree,error)&&doors.find(door)->fraction>0,"tangent opening");
    check(doors.reset(tree,error),"reset after touch");
    check(entities->registry.destroy(door)&&doors.request({actor,door,EntityKind::door},entities->registry)==DoorResult::ignored,"stale");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
