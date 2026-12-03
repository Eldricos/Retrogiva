// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/save_scene.h"
#include <algorithm>
#include <set>
namespace retrogiva::game::save {
Snapshot capture(std::string_view scene,const EntityScene& e,EntityId player,const Health& health,const PulseWeapon& weapon,const Inventory& inv,const Doors& doors,const Triggers& triggers,const Position& feet,float yaw,float pitch,bool third,bool complete){
    Snapshot s;s.scene=scene;s.player={e.registry.get(player)->spec.name,feet,health.find(e.registry,player)->current};
    s.yaw=yaw;s.pitch=pitch;s.thirdPerson=third;s.complete=complete;s.weapon=weapon.state();
    for(auto id:e.registry.snapshot(EntityKind::enemy)){auto* a=e.registry.get(id);s.enemies.push_back({a->spec.name,a->spec.transform.position,health.find(e.registry,id)->current});}
    for(const auto& d:doors.states())s.mechanisms.push_back({e.registry.get(d.entity)->spec.name,d.fraction,d.openRequested,d.locked});
    for(const auto& t:triggers.states())s.triggers.push_back({e.registry.get(t.entity)->spec.name,t.inside,t.fired});
    for(auto id:e.registry.snapshot(EntityKind::pickup))if(inv.collected(id))s.pickups.push_back(e.registry.get(id)->spec.name);
    s.keys.assign(inv.keys().begin(),inv.keys().end());return s;
}
bool restore(const Snapshot& s,EntityScene& e,EntityId player,Health& health,PulseWeapon& weapon,Inventory& inv,Doors& doors,Triggers& triggers,collision::Bvh& tree,collision::CharacterController& controller,std::string& error){
    auto fail=[&](const char* msg){error=msg;return false;};
    std::string bytes;if(!encode(s,bytes,error))return false;
    auto& r=e.registry;
    if(r.find(s.player.id)!=player||s.enemies.size()!=r.snapshot(EntityKind::enemy).size()||s.mechanisms.size()!=doors.states().size()||s.triggers.size()!=triggers.states().size())return fail("Scene entity mismatch");
    Health hp=health;PulseWeapon gun=weapon;Triggers trig=triggers;
    if(!hp.restore(r,player,s.player.hp)||!gun.restore(r,s.weapon)||(s.player.hp==0&&s.weapon.reloadLeft>0))return fail("Invalid player health or ammunition");
    std::vector<std::pair<EntityId,EntityTransform>> transforms;
    auto transform=[&](EntityId id,const Actor& a){
        auto* entity=r.get(id);if(!entity)return false;
        auto t=entity->spec.transform;t.position=a.feet;if(!validTransform(t))return false;transforms.emplace_back(id,t);return true;
    };
    if(!transform(player,s.player))return fail("Invalid player transform");
    for(const auto& a:s.enemies){auto id=r.find(a.id);auto* entity=r.get(id);if(!entity||entity->spec.kind!=EntityKind::enemy||!hp.restore(r,id,a.hp)||!transform(id,a))return fail("Invalid enemy");}
    std::vector<EntityId> pickups;std::set<std::string,std::less<>> keys(s.keys.begin(),s.keys.end()),derived;
    for(const auto& p:s.pickups){auto id=r.find(p);auto* entity=r.get(id);auto* b=e.binding(id);if(!entity||entity->spec.kind!=EntityKind::pickup||!b)return fail("Unknown pickup");pickups.push_back(id);derived.insert(b->resource);}
    if(keys!=derived)return fail("Inventory mismatch");
    auto ds=doors.states();
    for(auto& d:ds){auto it=std::find_if(s.mechanisms.begin(),s.mechanisms.end(),[&](const auto& m){return r.find(m.id)==d.entity;});
        if(it==s.mechanisms.end())return fail("Unknown mechanism");
        auto* b=e.binding(d.entity);
        if(d.initiallyLocked&&!it->locked&&(!b||!keys.contains(b->key)))return fail("Unlocked mechanism without key");
        d.fraction=it->fraction;d.openRequested=it->requested;d.locked=it->locked;
    }
    auto ts=trig.states();
    for(auto& t:ts){auto it=std::find_if(s.triggers.begin(),s.triggers.end(),[&](const auto& x){return r.find(x.id)==t.entity;});if(it==s.triggers.end())return fail("Unknown trigger");
        t.inside=it->inside;t.fired=it->fired;
    }
    if(!trig.restore(ts))return fail("Invalid trigger state");
    if(s.complete){
        auto finish=r.find("finish_zone");auto gate=r.find("exit_gate"),security=r.find("security_gate");
        auto g=std::find_if(ds.begin(),ds.end(),[&](const auto& d){return d.entity==gate;});
        auto k=std::find_if(ds.begin(),ds.end(),[&](const auto& d){return d.entity==security;});
        if(!finish||g==ds.end()||k==ds.end()||k->locked||!keys.contains("red"))return fail("Invalid completed objective");
    }
    Doors staged=doors;collision::Bvh fresh;
    if(!staged.restore(ds,fresh,error))return false;
    collision::CharacterController body;
    if(!body.reset(controller.config(),s.player.feet))return fail("Invalid player position");
    auto clear=[&](const Position& p){collision::CharacterState state;state.feet=p;std::vector<collision::Contact> contacts;
        if(!collision::contacts(fresh,collision::body(controller.config(),state),contacts))return false;
        return std::none_of(contacts.begin(),contacts.end(),[](const auto& c){return c.separation<-.005;});};
    for(const auto& [id,t]:transforms)if(hp.canAct(r,id)&&!clear(t.position))return fail("Actor overlaps collision");
    // Establish ground support on the staged platform so the next lift tick
    // can carry the restored player. Reject unsupported/penetrating positions.
    collision::CharacterReport report;
    if(!body.advance(fresh,{},collision::characterTick,&report)||report.stuck||!body.state().grounded)return fail("Save requires grounded player");
    // Registry is noncopyable; all transforms/IDs were checked above.
    // Inventory validates its complete input before changing any pickup.
    if(!inv.restore(e,pickups,keys))return fail("Invalid inventory");
    for(const auto& [id,t]:transforms)r.setTransform(id,t);
    health=std::move(hp);weapon=std::move(gun);triggers=std::move(trig);
    doors=std::move(staged);tree=std::move(fresh);controller=body;error.clear();return true;
}
}
