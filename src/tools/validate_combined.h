// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/inventory.h"
#include "game/triggers.h"
#include "world/indoor_world.h"
#include "world/scene_lights.h"
#include "viewer/scene_viewer.h"
#include <cmath>
#include <iostream>
namespace retrogiva::tools {
inline bool validateCombined(const assets::StaticAsset& asset,std::string& error){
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
    CharacterController player;
    auto home=viewer::cameraFor(asset.scene).home;home[1]-=1.6f;
    if(!player.reset({},home))return fail("Spawn reset");
    std::vector<TriggerEvent> events;
    InteractionConfig cfg;cfg.sources=doors.sources();
    auto step=[&](CharacterInput input){
        if(!doors.advanceWithPlayer(1./60,player,tree,error)||!player.advance(tree,input,1./60))return false;
        for(const auto& lift:doors.states())if(lift.elevator){
            auto t=r.get(lift.entity)->spec.transform;auto* b=entities->binding(lift.entity);
            for(int j=0;j<3;++j)t.position[j]=b->authoredWorld[12+j]+doors.offsets()[lift.node][j];
            if(!r.setTransform(lift.entity,t))return false;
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
    // Scripted player route; use exactly the same target query and simulation
    // as interactive runtime. Deliberate stops allow mechanism travel.
    if(!wait(10)||!walk(0, -2.5f)||!use("entry_gate",AccessResult::ignored,DoorResult::opening)||!wait(70))return fail("Entry gate");
    if(!walk(0,-10.5f)||!wait(70)||!doors.find(r.find("plate_gate"))->openRequested||
       !walk(0,-15)||!wait(70)||doors.find(r.find("plate_gate"))->fraction>.01)return fail("Pressure plate passage");
    if(!walk(-2,-15)||!use("red_card",AccessResult::collected,DoorResult::ignored)||!inv.has("red"))return fail("Collect red card");
    if(!walk(0,-25.8f)||!walk(-.9f,-26.6f)||!use("reader",AccessResult::granted,DoorResult::ignored)||!wait(70))return fail("Security reader");
    if(!walk(0,-26.6f)||!walk(0,-31.8f)||!wait(10)||!player.state().grounded||
       !use("lift",AccessResult::ignored,DoorResult::ascending)||!wait(140)||player.state().feet[1]<2.1f)return fail("Lift ride");
    if(!walk(0,-39.8f)||!wait(70)||doors.find(r.find("exit_gate"))->fraction<.99||!walk(0,-43))return fail("Exit passage");
    auto* finish=entities->binding(r.find("finish_zone"));if(!finish)return fail("Missing finish");
    const auto& n=asset.scene.nodes[finish->node];auto feet=player.state().feet;
    for(int j=0;j<3;++j)if(feet[j]<n.minimum[j]||feet[j]>n.maximum[j])return fail("Finish bounds");
    if(!inv.reset(*entities)||!doors.reset(tree,error)||!inv.keys().empty()||!doors.find(r.find("security_gate"))->locked)return fail("Reset");
    triggers.reset();
    std::cout<<"COMBINED PASS rooms=6 portals=5 stages=6\n";return true;
}
}
