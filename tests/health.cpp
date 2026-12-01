// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/health.h"
#include <iostream>
#include <stdexcept>
#include <limits>
using namespace retrogiva::game;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
int main(){try{
    Registry r;std::string error;
    auto make=[&](const char* name,EntityKind kind,bool enabled=true){
        EntitySpec spec;spec.name=name;spec.kind=kind;spec.enabled=enabled;EntityId id;
        check(r.create(spec,id,error),"create");return id;
    };
    auto player=make("player",EntityKind::player),enemy=make("enemy",EntityKind::enemy),
        door=make("door",EntityKind::door),disabled=make("disabled",EntityKind::enemy,false);
    Health hp;check(hp.initialize(r),"initialize");
    check(hp.canAct(r,player)&&hp.canAct(r,enemy)&&!hp.find(r,door)&&!hp.find(r,disabled),"defaults");
    check(!hp.attach(r,player,100,100)&&!hp.attach(r,door,100,100)&&!hp.attach(r,disabled,100,100),"reject attach");
    auto hit=[&](int n){return hp.damage(r,{player,enemy,n,DamageKind::combat});};
    check(hit(0).result==HealthResult::invalid&&hit(-1).result==HealthResult::invalid&&hit(std::numeric_limits<int>::max()).result==HealthResult::invalid,"invalid damage");
    check(hp.damage(r,{player,{},20,DamageKind::combat}).result==HealthResult::invalid,"anonymous combat");
    auto e=hit(25);check(e.result==HealthResult::damaged&&e.before==100&&e.after==75&&e.source==enemy&&e.target==player,"damage event");
    check(hp.heal(r,player,20).after==95&&hp.heal(r,player,20).after==100&&hp.heal(r,player,1).result==HealthResult::unchanged,"heal clamp");
    check(hp.heal(r,player,-5).result==HealthResult::invalid,"invalid heal");
    check(hit(maxHealthPoints).result==HealthResult::killed&&hp.find(r,player)->dead()&&!hp.canAct(r,player)&&r.alive(player),"lethal saturation");
    check(hit(1).result==HealthResult::alreadyDead&&hp.heal(r,player,100).result==HealthResult::alreadyDead,"no duplicate death or heal resurrection");
    check(hp.damage(r,{enemy,player,1,DamageKind::combat}).result==HealthResult::invalid,"dead attacker");
    hp.reset(r);check(hp.canAct(r,player)&&hp.find(r,player)->current==100,"reset restores");
    check(r.setEnabled(enemy,false)&&hit(1).result==HealthResult::invalid,"disabled attacker");
    check(hp.damage(r,{enemy,{},10,DamageKind::environment}).result==HealthResult::ignored,"disabled target");
    check(r.setEnabled(enemy,true),"enable");
    check(r.destroy(enemy)&&!hp.find(r,enemy)&&hit(1).result==HealthResult::invalid,"stale source");
    auto replacement=make("replacement",EntityKind::enemy);
    check(replacement.slot==enemy.slot&&replacement.generation!=enemy.generation&&!hp.find(r,replacement),"generation isolation");
    check(!hp.attach(r,replacement,0,0)&&!hp.attach(r,replacement,50,51)&&hp.attach(r,replacement,50,35),"custom initial");
    check(hp.damage(r,{replacement,{},5,DamageKind::environment}).after==30,"environment damage");
    hp.reset(r);check(hp.find(r,replacement)->current==35,"reset custom initial");
    Registry other;EntityId foreign;EntitySpec spec;spec.kind=EntityKind::player;check(other.create(spec,foreign,error),"other");
    check(!hp.find(other,foreign)&&!hp.attach(other,foreign,100,100),"registry isolation");
    check(r.destroy(replacement),"destroy replacement");hp.prune(r);check(!hp.find(r,replacement),"prune");
    r.clear();hp.reset(r);check(!hp.find(r,player),"clear");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
