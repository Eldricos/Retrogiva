// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/inventory.h"
#include "game/enemy_brain.h"
#include "game/aim.h"
#include "game/save_scene.h"
#include "game/gameplay_audio.h"
#include "game/effects.h"
#include "game/triggers.h"
#include "world/indoor_world.h"
#include "world/scene_lights.h"
#include "viewer/scene_viewer.h"
#include <cmath>
#include <iostream>
namespace retrogiva::tools {
inline bool validateCombined(const assets::StaticAsset& asset,std::string& error,bool integrated=false,bool verticalSlice=false){
    using namespace game;
    using namespace collision;
    std::unique_ptr<EntityScene> entities;
    if(!importEntities(asset.scene,entities,error))return false;
    auto& r=entities->registry;auto actor=r.find("spawn");
    Doors doors;Bvh tree;Triggers triggers;Inventory inv;world::IndoorWorld indoor;
    if(!doors.initialize(asset.scene,*entities,tree,error)||!triggers.initialize(asset.scene,*entities,error)||
       !inv.initialize(*entities,actor)||!world::build(asset.scene,indoor,error))return false;
    auto fail=[&](const char* s){error=s;return false;};
    if(indoor.rooms.size()!=6||indoor.portals.size()!=5||world::sceneLights(asset.scene,indoor).size()!=6||
       triggers.states().size()!=2||doors.states().size()!=5)return fail("Combined scene structure");
    if(verticalSlice){
        std::vector<AmbientSound> audio;Effects fx;
        if(!importAudio(asset.scene,audio,error)||audio.size()!=3||!fx.reset(asset.scene,error)||fx.emitters()!=3)return fail("Vertical slice ambient sources");
        for(const char* room:{"entrance","engineering","storage","security","shaft","control"}){
            std::string sign=std::string(room)+"_sign";bool found=false;
            for(const auto& n:asset.scene.nodes)if(n.active&&n.metadata.id==sign&&n.metadata.visible)found=true;
            if(!found)return fail("Missing sector sign");
        }
    }
    Health hp;PulseWeapon weapon;Combat combat;navigation::NavMesh nav;
    struct Agent {EntityId id;Position home;EnemyBrain brain;};
    std::vector<Agent> agents;
    if(integrated){
        if(!hp.initialize(r)||!weapon.initialize(r,actor,hp)||!combat.initialize(*entities,error)||!nav.build(asset.scene,error))return false;
        for(auto id:r.snapshot(EntityKind::enemy)){
            Agent a{id,r.get(id)->spec.transform.position,{}};
            if(!a.brain.reset(r,id,a.home,verticalSlice))return fail("Integrated brain reset");
            agents.push_back(std::move(a));
        }
        if(agents.size()!=2||nav.components()!=2||nav.triangles().size()!=4)return fail("Integrated navigation structure");
    }
    CharacterController player;
    auto home=viewer::cameraFor(asset.scene).home;home[1]-=1.6f;
    if(!player.reset({},home))return fail("Spawn reset");
    std::vector<TriggerEvent> events;
    InteractionConfig cfg;cfg.sources=doors.sources();
    auto step=[&](CharacterInput input){
        std::vector<Capsule> occupancy;
        if(verticalSlice)for(auto& a:agents)if(hp.canAct(r,a.id))occupancy.push_back(body({},a.brain.follower().state()));
        if(!doors.advanceWithPlayer(1./60,player,tree,error,occupancy)||!player.advance(tree,input,1./60))return false;
        for(const auto& lift:doors.states())if(lift.elevator){
            auto t=r.get(lift.entity)->spec.transform;auto* b=entities->binding(lift.entity);
            for(int j=0;j<3;++j)t.position[j]=b->authoredWorld[12+j]+doors.offsets()[lift.node][j];
            if(!r.setTransform(lift.entity,t))return false;
        }
        if(integrated){
            auto transform=r.get(actor)->spec.transform;transform.position=player.state().feet;
            if(!r.setTransform(actor,transform)||weapon.advance(r,hp,1./60)==WeaponResult::invalid)return false;
            for(auto& a:agents){BrainReport report;if(!a.brain.advance(r,hp,actor,nav,tree,1./60,report))return false;}
            if(!hp.canAct(r,actor))return false;
        }
        return triggers.update(r,player.state().feet,doors,events);
    };
    auto wait=[&](int frames){for(int i=0;i<frames;++i)if(!step({}))return false;return true;};
    auto walk=[&](float x,float z){
        for(int i=0;i<1200;++i){
            auto p=player.state().feet;float dx=x-p[0],dz=z-p[2];float len=std::hypot(dx,dz);
            if(len<.045f)return true;
            float speed=std::min(1.f,len*12.f);
            if(!step({dx/len*speed,dz/len*speed}))return false;
        }
        return false;
    };
    auto use=[&](const char* name,AccessResult access,DoorResult motion){
        auto id=r.find(name);auto* target=r.get(id);if(!target)return false;
        auto origin=player.state().feet;origin[1]+=1.2f;
        auto p=target->spec.transform.position;
        Position dir{p[0]-origin[0],0,p[2]-origin[2]};
        if(std::hypot(dir[0],dir[2])<1e-5)dir={0,0,-1};
        std::optional<InteractionEvent> event;
        if(!requestInteraction(r,tree,actor,origin,dir,cfg,event)||!event||event->target!=id)return false;
        return inv.request(*event,*entities,doors).result==access&&doors.request(*event,r)==motion;
    };
    auto defeat=[&](const char* name){
        if(!integrated)return true;
        auto target=r.find(name);
        for(int i=0;i<4;++i){
            if(!wait(20))return false;
            if(!weapon.state().loaded){
                if(weapon.reload(r,hp)!=WeaponResult::reloadStarted||!wait(80))return false;
            }
            auto eye=player.state().feet;eye[1]+=1.6f;
            auto point=r.get(target)->spec.transform.position;point[1]+=.9f;
            Position direction{};for(int j=0;j<3;++j)direction[j]=point[j]-eye[j];
            ScreenAim aim;if(!screenAim(combat,r,hp,actor,eye,eye,direction,tree,aim)||aim.preview.target!=target)return false;
            auto reply=weapon.fire(r,hp,aim.ray);CombatEvent event;
            if(!reply.shot||!combat.resolve(r,hp,*reply.shot,event,tree)||event.hit.target!=target)return false;
            if(verticalSlice)for(auto& a:agents)if(a.id==target)a.brain.interruptAttack();
        }
        return !hp.canAct(r,target);
    };
    // Scripted player route; use exactly the same target query and simulation
    // as interactive runtime. Deliberate stops allow mechanism travel.
    if(!wait(10)||!walk(0, -2.5f)||!use("entry_gate",AccessResult::ignored,DoorResult::opening)||!wait(70))return fail("Entry gate");
    if(integrated&&(!walk(0,-6.2f)||!defeat(verticalSlice?"ai_automaton_refined_engineering":"ai_automaton_engineering")))return fail("Engineering encounter");
    if(!walk(0,-10.5f)||!wait(70)||!doors.find(r.find("plate_gate"))->openRequested||
       !walk(0,-15)||!wait(70)||doors.find(r.find("plate_gate"))->fraction>.01)return fail("Pressure plate passage");
    if(integrated&&(!walk(0,-15.5f)||!defeat(verticalSlice?"ai_automaton_refined_storage":"ai_automaton_storage")))return fail("Storage encounter");
    if(!walk(-2,-15)||!use("red_card",AccessResult::collected,DoorResult::ignored)||!inv.has("red"))return fail("Collect red card");
    if(!walk(0,-25.8f)||!walk(-.9f,-26.6f)||!use("reader",AccessResult::granted,DoorResult::ignored)||!wait(70))return fail("Security reader");
    if(!walk(0,-26.6f)||!walk(0,-31.8f)||!wait(10)||!player.state().grounded||
       !use("lift",AccessResult::ignored,DoorResult::ascending)||!wait(140)||player.state().feet[1]<2.1f)return fail("Lift ride");
    if(!walk(0,-39.8f)||!wait(70)||doors.find(r.find("exit_gate"))->fraction<.99||!walk(0,-43))return fail("Exit passage");
    auto* finish=entities->binding(r.find("finish_zone"));if(!finish)return fail("Missing finish");
    const auto& n=asset.scene.nodes[finish->node];auto feet=player.state().feet;
    for(int j=0;j<3;++j)if(feet[j]<n.minimum[j]||feet[j]>n.maximum[j])return fail("Finish bounds");
    if(verticalSlice){
        auto snap=save::capture("vertical-slice-native",*entities,actor,hp,weapon,inv,doors,triggers,player.state().feet,0,0,true,true);
        std::string bytes;save::Snapshot loaded;
        if(!save::encode(snap,bytes,error)||!save::decode(bytes,snap.scene,loaded,error)||
           !save::restore(loaded,*entities,actor,hp,weapon,inv,doors,triggers,tree,player,error))return false;
        if(!inv.has("red")||doors.find(r.find("security_gate"))->locked||!loaded.complete)return fail("Vertical slice completed save");
        for(auto& a:agents)if(hp.canAct(r,a.id))return fail("Vertical slice restored enemy");
    }
    if(!inv.reset(*entities)||!doors.reset(tree,error)||!inv.keys().empty()||!doors.find(r.find("security_gate"))->locked)return fail("Reset");
    triggers.reset();
    if(integrated){
        for(auto& a:agents)if(hp.canAct(r,a.id))return fail("Integrated enemy clear");
        hp.reset(r);combat.reset();if(!weapon.reset(r))return fail("Integrated weapon reset");
        for(auto& a:agents){
            auto t=r.get(a.id)->spec.transform;t.position=a.home;
            if(!r.setTransform(a.id,t)||!a.brain.reset(r,a.id,a.home,verticalSlice)||!hp.canAct(r,a.id))return fail("Integrated enemy reset");
        }
        if(hp.find(r,actor)->current!=100||weapon.state().loaded!=6||weapon.state().reserve!=24)return fail("Integrated player reset");
        if(verticalSlice)std::cout<<"VERTICAL SLICE PASS rooms=6 enemies=2 encounters=2 objective=1 save=1 reset=1\n";
        else std::cout<<"INTEGRATED PASS rooms=6 enemies=2 encounters=2 objective=1 reset=1\n";
    }else std::cout<<"COMBINED PASS rooms=6 portals=5 stages=6\n";
    return true;
}
}
