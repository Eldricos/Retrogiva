// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/weapon.h"
#include <algorithm>
#include <cmath>
#include <limits>
namespace retrogiva::game {
bool makeAimRay(const Position& origin,const Position& direction,AimRay& out){
    for(float v:origin)if(!std::isfinite(v)||std::abs(v)>1e6f)return false;
    for(float v:direction)if(!std::isfinite(v))return false;
    double len=std::hypot(double(direction[0]),double(direction[1]),double(direction[2]));
    if(len<1e-6||len>1e6)return false;
    AimRay next;next.origin=origin;
    for(int i=0;i<3;++i)next.direction[i]=float(direction[i]/len);
    out=next;return true;
}
const char* weaponResultName(WeaponResult r){
    switch(r){
    case WeaponResult::inactive:return "INACTIVE";case WeaponResult::fired:return "FIRED";
    case WeaponResult::cooldown:return "COOLDOWN";case WeaponResult::empty:return "EMPTY";
    case WeaponResult::reloading:return "RELOADING";case WeaponResult::reloadStarted:return "RELOAD_STARTED";
    case WeaponResult::full:return "FULL";case WeaponResult::noReserve:return "NO_RESERVE";
    case WeaponResult::reloadComplete:return "RELOAD_COMPLETE";case WeaponResult::ready:return "READY";
    default:return "INVALID";
    }
}
bool PulseWeapon::active(const Registry& r,const Health& h)const{return owner_==&r&&h.canAct(r,actor_);}
bool PulseWeapon::initialize(const Registry& r,EntityId actor,const Health& h,PulseConfig config){
    if(!h.canAct(r,actor)||config.capacity<1||config.capacity>1000||config.reserve<0||config.reserve>100000||
       !std::isfinite(config.cooldown)||config.cooldown<.01||config.cooldown>60||
       !std::isfinite(config.reloadSeconds)||config.reloadSeconds<.01||config.reloadSeconds>60)return false;
    owner_=&r;actor_=actor;config_=config;state_={config.capacity,config.reserve,0,0,0};return true;
}
bool PulseWeapon::reset(const Registry& r){
    if(owner_!=&r||!r.alive(actor_))return false;
    state_={config_.capacity,config_.reserve,0,0,0};return true;
}
bool PulseWeapon::restore(const Registry& r,const WeaponState& s){
    if(owner_!=&r||!r.alive(actor_)||s.loaded<0||s.loaded>config_.capacity||s.reserve<0||s.reserve>config_.reserve||
       s.loaded+s.reserve>config_.capacity+config_.reserve||s.sequence!=uint64_t(config_.capacity+config_.reserve-s.loaded-s.reserve)||
       !std::isfinite(s.cooldownLeft)||s.cooldownLeft<0||s.cooldownLeft>config_.cooldown||
       !std::isfinite(s.reloadLeft)||s.reloadLeft<0||s.reloadLeft>config_.reloadSeconds||
       (s.reloadLeft>0&&(s.loaded==config_.capacity||!s.reserve)))return false;
    state_=s;return true;
}
void PulseWeapon::cancelReload(){state_.reloadLeft=0;}
WeaponResult PulseWeapon::advance(const Registry& r,const Health& h,double dt){
    if(owner_!=&r||!std::isfinite(dt)||dt<0||dt>.25)return WeaponResult::invalid;
    if(!active(r,h)){cancelReload();return WeaponResult::inactive;}
    state_.cooldownLeft=std::max(0.,state_.cooldownLeft-dt);
    if(state_.cooldownLeft<1e-9)state_.cooldownLeft=0;
    if(state_.reloadLeft>0){
        state_.reloadLeft=std::max(0.,state_.reloadLeft-dt);
        if(state_.reloadLeft<1e-9){
            state_.reloadLeft=0;
            int count=std::min(config_.capacity-state_.loaded,state_.reserve);
            state_.loaded+=count;state_.reserve-=count;
            return WeaponResult::reloadComplete;
        }
        return WeaponResult::reloading;
    }
    return state_.cooldownLeft>0?WeaponResult::cooldown:WeaponResult::ready;
}
WeaponReply PulseWeapon::fire(const Registry& r,const Health& h,const AimRay& ray){
    if(!active(r,h))return {WeaponResult::inactive,{}};
    AimRay aim;if(!makeAimRay(ray.origin,ray.direction,aim))return {};
    if(state_.reloadLeft>0)return {WeaponResult::reloading,{}};
    if(state_.cooldownLeft>0)return {WeaponResult::cooldown,{}};
    if(!state_.loaded)return {WeaponResult::empty,{}};
    if(state_.sequence==std::numeric_limits<uint64_t>::max())return {};
    --state_.loaded;state_.cooldownLeft=config_.cooldown;
    return {WeaponResult::fired,ShotEvent{actor_,++state_.sequence,aim}};
}
WeaponResult PulseWeapon::reload(const Registry& r,const Health& h){
    if(!active(r,h))return WeaponResult::inactive;
    if(state_.reloadLeft>0)return WeaponResult::reloading;
    if(state_.loaded==config_.capacity)return WeaponResult::full;
    if(!state_.reserve)return WeaponResult::noReserve;
    state_.reloadLeft=config_.reloadSeconds;
    return WeaponResult::reloadStarted;
}
}
