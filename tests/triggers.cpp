// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/triggers.h"
#include <iostream>
#include <stdexcept>
#include <limits>
using namespace retrogiva::game;
using namespace retrogiva::assets;
using namespace retrogiva::collision;
void check(bool ok,const char* m){if(!ok)throw std::runtime_error(m);}
SceneNode node(ObjectKind kind,const char* id){
    SceneNode n;n.active=true;n.metadata.version=1;n.metadata.kind=kind;n.metadata.id=id;n.world=reluva::gfx::identity();return n;
}
int main(){try{
    StaticScene s;s.nodes={node(ObjectKind::door,"door"),node(ObjectKind::door,"locked"),node(ObjectKind::elevator,"lift"),
        node(ObjectKind::trigger,"hold"),node(ObjectKind::trigger,"once"),node(ObjectKind::trigger,"exit"),node(ObjectKind::trigger,"guard")};
    StaticPrimitive p;
    for(auto q:std::vector<Position>{{-1,0,0},{1,0,0},{1,2,0},{-1,2,0}}){
        reluva::gfx::Vertex v{};for(int j=0;j<3;++j)v.pos[j]=q[j];p.vertices.push_back(v);
    }
    p.indices={0,1,2,0,2,3};StaticMesh mesh;mesh.primitives.push_back(p);s.geometry.meshes.push_back(mesh);
    for(int i=0;i<3;++i){s.nodes[i].mesh=0;s.nodes[i].world[12]=float(20+i*3);}
    s.nodes[1].metadata.key="red";
    auto configure=[&](int i,int target,TriggerMode mode,TriggerAction action){
        auto& n=s.nodes[i];n.metadata.target=s.nodes[target].metadata.id;n.metadata.targetNode=target;n.metadata.triggerMode=mode;n.metadata.triggerAction=action;
        n.hasBounds=true;n.minimum={float(i*3),-.1f,-1};n.maximum={float(i*3+1),1,1};
    };
    configure(3,0,TriggerMode::hold,TriggerAction::open);
    configure(4,2,TriggerMode::once,TriggerAction::toggle);
    configure(5,0,TriggerMode::exit,TriggerAction::open);
    configure(6,1,TriggerMode::enter,TriggerAction::open);
    std::unique_ptr<EntityScene> scene;std::string error;check(importEntities(s,scene,error),"import");
    Doors doors;Bvh tree;check(doors.initialize(s,*scene,tree,error),"doors");
    Triggers triggers;check(triggers.initialize(s,*scene,error),"triggers");
    auto& reg=scene->registry;auto door=reg.find("door"),lift=reg.find("lift"),locked=reg.find("locked");
    std::vector<TriggerEvent> events;
    auto update=[&](float x){check(triggers.update(reg,{x,0,0},doors,events),"update");};
    update(9.5f);check(events.size()==1&&events[0].entering&&doors.find(door)->openRequested,"hold enter");
    update(9.5f);check(events.empty(),"no repeat inside");
    update(0);check(events.size()==1&&!events[0].entering&&!doors.find(door)->openRequested,"hold exit");
    update(12.5f);check(events.size()==1&&doors.find(lift)->openRequested,"once");
    update(0);update(12.5f);check(events.empty()&&doors.find(lift)->openRequested,"once consumed");
    update(15.5f);check(events.empty(),"exit waits");
    update(0);check(events.size()==1&&doors.find(door)->openRequested,"exit fires");
    update(18.5f);check(events.size()==1&&events[0].result==DoorResult::locked&&doors.find(locked)->locked&&!doors.find(locked)->openRequested,"no lock bypass");
    check(doors.reset(tree,error),"reset doors");triggers.reset();
    update(12.5f);check(events.size()==1&&doors.find(lift)->openRequested,"once rearmed");
    check(reg.destroy(door),"destroy target");update(9.5f);check(events.size()==1&&events[0].result==DoorResult::ignored,"stale target");
    // Leaving the hold volume still emits an ignored exit for its destroyed
    // target. Verify that edge separately before testing the disabled guard.
    update(0);check(events.size()==1&&!events[0].entering&&events[0].source==reg.find("hold")&&events[0].result==DoorResult::ignored,"stale target exit");
    check(reg.setEnabled(reg.find("guard"),false),"disable");
    update(18.5f);check(events.empty(),"disabled source");
    check(!triggers.update(reg,{std::numeric_limits<float>::infinity(),0,0},doors,events),"invalid point");
    s.nodes[3].hasBounds=false;check(!triggers.initialize(s,*scene,error)&&triggers.states().size()==4,"transactional init");
    ObjectMetadata m;check(parseObjectMetadata(R"({"rg_version":1,"rg_id":"t","rg_kind":"trigger","rg_target":"d","rg_trigger_mode":"hold","rg_trigger_action":"open"})",m,error)&&m.triggerMode==TriggerMode::hold,"parse");
    check(!parseObjectMetadata(R"({"rg_version":1,"rg_id":"t","rg_kind":"trigger","rg_target":"d","rg_trigger_mode":"hold","rg_trigger_action":"toggle"})",m,error),"reject hold toggle");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
