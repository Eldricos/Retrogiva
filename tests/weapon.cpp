// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/weapon.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace retrogiva::game;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
int main(){try{
    Registry r;EntitySpec s;s.kind=EntityKind::player;EntityId id;std::string error;
    check(r.create(s,id,error),"create");Health hp;check(hp.initialize(r),"health");
    PulseWeapon w;check(w.initialize(r,id,hp),"initialize");
    check(w.state().loaded==6&&w.state().reserve==24,"defaults");
    AimRay ray;check(makeAimRay({1,2,3},{0,3,-4},ray)&&std::abs(ray.direction[1]-.6f)<1e-6f,"normalized aim");
    auto prior=ray;check(!makeAimRay({0,0,0},{0,0,0},ray)&&ray.direction==prior.direction,"invalid aim transactional");
    check(w.reload(r,hp)==WeaponResult::full,"full reload");
    auto shot=w.fire(r,hp,ray);check(shot.result==WeaponResult::fired&&shot.shot&&shot.shot->actor==id&&shot.shot->sequence==1&&shot.shot->aim.origin==ray.origin&&w.state().loaded==5,"shot");
    check(w.fire(r,hp,ray).result==WeaponResult::cooldown&&w.state().loaded==5,"cooldown");
    check(w.advance(r,hp,.31)==WeaponResult::invalid&&w.state().cooldownLeft==.30,"invalid dt");
    check(w.advance(r,hp,.15)==WeaponResult::cooldown&&w.advance(r,hp,.15)==WeaponResult::ready,"cooldown expiry");
    for(int i=0;i<5;++i){
        check(w.fire(r,hp,ray).result==WeaponResult::fired,"fire remaining");
        w.advance(r,hp,.15);w.advance(r,hp,.15);
    }
    check(w.fire(r,hp,ray).result==WeaponResult::empty&&w.state().sequence==6,"empty");
    check(w.reload(r,hp)==WeaponResult::reloadStarted&&w.state().reserve==24,"reload start");
    check(w.fire(r,hp,ray).result==WeaponResult::reloading&&w.reload(r,hp)==WeaponResult::reloading,"reload gate");
    for(int i=0;i<5;++i)check(w.advance(r,hp,.2)==WeaponResult::reloading,"reload ticking");
    check(w.advance(r,hp,.2)==WeaponResult::reloadComplete&&w.state().loaded==6&&w.state().reserve==18,"reload transfer");
    check(w.fire(r,hp,{{0,0,0},{0,0,0}}).result==WeaponResult::invalid&&w.state().loaded==6,"bad ray");
    check(w.fire(r,hp,ray).result==WeaponResult::fired&&w.reload(r,hp)==WeaponResult::reloadStarted,"partial reload");
    hp.damage(r,{id,{},100,DamageKind::diagnostic});
    check(w.advance(r,hp,.2)==WeaponResult::inactive&&w.state().reloadLeft==0&&w.state().reserve==18,"death cancels reload");
    check(w.fire(r,hp,ray).result==WeaponResult::inactive&&w.reload(r,hp)==WeaponResult::inactive,"dead gate");
    hp.reset(r);check(w.reset(r)&&w.state().sequence==0&&w.state().loaded==6&&w.state().reserve==24,"reset");
    check(!w.initialize(r,id,hp,{0,1,.3,1.2})&&w.state().loaded==6,"bad config");
    check(w.initialize(r,id,hp,{2,1,.1,.2}),"small config");
    for(int i=0;i<2;++i){check(w.fire(r,hp,ray).result==WeaponResult::fired,"small fire");w.advance(r,hp,.1);}
    check(w.reload(r,hp)==WeaponResult::reloadStarted&&w.advance(r,hp,.2)==WeaponResult::reloadComplete&&w.state().loaded==1&&w.state().reserve==0,"partial reserve");
    check(w.reload(r,hp)==WeaponResult::noReserve,"no reserve");
    check(r.setEnabled(id,false)&&w.fire(r,hp,ray).result==WeaponResult::inactive,"disabled");
    check(r.destroy(id)&&!w.reset(r)&&w.fire(r,hp,ray).result==WeaponResult::inactive,"stale actor");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
