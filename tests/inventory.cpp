// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/inventory.h"
#include <iostream>
#include <stdexcept>
using namespace retrogiva::game;
using namespace retrogiva::assets;
using namespace retrogiva::collision;
void check(bool ok,const char* m){if(!ok)throw std::runtime_error(m);}
SceneNode node(ObjectKind k,const std::string& name){
    SceneNode n;n.active=true;n.metadata.version=1;n.metadata.kind=k;n.metadata.id=name;n.world=reluva::gfx::identity();return n;
}
int main(){try{
    StaticScene s;
    s.nodes={node(ObjectKind::player_spawn,"spawn"),node(ObjectKind::door,"door"),
        node(ObjectKind::keycard_reader,"reader"),node(ObjectKind::pickup,"card"),
        node(ObjectKind::pickup,"duplicate"),node(ObjectKind::pickup,"wrong")};
    s.nodes[1].mesh=0;s.nodes[1].metadata.key="red";
    s.nodes[2].metadata.key="red";s.nodes[2].metadata.target="door";s.nodes[2].metadata.targetNode=1;
    s.nodes[3].metadata.resource=s.nodes[4].metadata.resource="red";s.nodes[5].metadata.resource="blue";
    StaticPrimitive p;
    for(auto pos:std::vector<Position>{{-1,0,0},{1,0,0},{1,2,0},{-1,2,0}}){
        reluva::gfx::Vertex v{};for(int i=0;i<3;++i)v.pos[i]=pos[i];p.vertices.push_back(v);
    }
    p.indices={0,1,2,0,2,3};StaticMesh mesh;mesh.primitives.push_back(p);s.geometry.meshes.push_back(mesh);
    // Capacity fixture: distinct cards beyond the limit.
    for(size_t i=0;i<maxKeys;++i){
        auto n=node(ObjectKind::pickup,"extra"+std::to_string(i));
        n.metadata.resource=n.metadata.id;s.nodes.push_back(n);
    }
    std::unique_ptr<EntityScene> scene;std::string err;check(importEntities(s,scene,err),"import");
    auto& reg=scene->registry;auto actor=reg.find("spawn"),door=reg.find("door"),reader=reg.find("reader"),card=reg.find("card"),dup=reg.find("duplicate"),wrong=reg.find("wrong");
    Doors doors;Bvh tree;check(doors.initialize(s,*scene,tree,err),"doors");
    Inventory inv;check(inv.initialize(*scene,actor),"inventory");
    auto request=[&](EntityId id,EntityKind kind){return inv.request({actor,id,kind},*scene,doors);};
    check(request(reader,EntityKind::keycardReader).result==AccessResult::denied&&doors.find(door)->locked,"deny no key");
    check(request(wrong,EntityKind::pickup).result==AccessResult::collected&&inv.has("blue"),"wrong card");
    check(request(reader,EntityKind::keycardReader).result==AccessResult::denied,"deny wrong key");
    check(request(card,EntityKind::pickup).result==AccessResult::collected&&inv.has("red")&&!reg.get(card)->spec.enabled,"collect");
    check(request(card,EntityKind::pickup).result==AccessResult::invalid,"no repeat");
    check(request(dup,EntityKind::pickup).result==AccessResult::duplicate&&inv.keys().size()==2,"duplicate");
    std::vector<uint8_t> mask(s.nodes.size(),1);size_t visible=s.nodes.size();
    inv.applyVisibility(mask,visible,*scene);
    check(!mask[3]&&!mask[4]&&!mask[5]&&visible==s.nodes.size()-3,"hide collected");
    inv.applyVisibility(mask,visible,*scene);check(visible==s.nodes.size()-3,"mask idempotent");
    check(request(reader,EntityKind::keycardReader).result==AccessResult::granted&&!doors.find(door)->locked&&doors.find(door)->openRequested,"unlock open");
    check(request(reader,EntityKind::keycardReader).result==AccessResult::granted&&doors.find(door)->openRequested&&inv.has("red"),"idempotent reusable");
    check(doors.request({actor,door,EntityKind::door},reg)==DoorResult::closing,"manual close");
    check(request(reader,EntityKind::keycardReader).result==AccessResult::granted&&doors.find(door)->openRequested,"reader reopen");
    check(inv.request({door,reader,EntityKind::keycardReader},*scene,doors).result==AccessResult::invalid,"wrong actor");
    for(size_t i=0;i<maxKeys-2;++i)check(request(reg.find("extra"+std::to_string(i)),EntityKind::pickup).result==AccessResult::collected,"fill");
    auto extra=reg.find("extra"+std::to_string(maxKeys-2));
    check(request(extra,EntityKind::pickup).result==AccessResult::full&&reg.get(extra)->spec.enabled,"capacity");
    check(inv.reset(*scene)&&doors.reset(tree,err)&&inv.keys().empty()&&reg.get(card)->spec.enabled&&doors.find(door)->locked&&!doors.find(door)->openRequested,"reset");
    check(request(reader,EntityKind::keycardReader).result==AccessResult::denied,"reset access");
    check(reg.destroy(door)&&request(reader,EntityKind::keycardReader).result==AccessResult::invalid,"stale door");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
