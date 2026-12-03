// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/health.h"
namespace retrogiva::game {
// Fictional pulse weapon. Gameplay units only; no ballistic simulation.
// State is independent of input devices, graphics and collision.
struct PulseConfig {
    int capacity=6,reserve=24;
    double cooldown=.30,reloadSeconds=1.2;
};
struct AimRay {Position origin{},direction{0,0,-1};};
bool makeAimRay(const Position& origin,const Position& direction,AimRay&);
enum class WeaponResult { invalid, inactive, fired, cooldown, empty, reloading, reloadStarted, full, noReserve, reloadComplete, ready };
struct ShotEvent {EntityId actor;uint64_t sequence=0;AimRay aim;};
struct WeaponReply {WeaponResult result=WeaponResult::invalid;std::optional<ShotEvent> shot;};
struct WeaponState {
    int loaded=0,reserve=0;
    double cooldownLeft=0,reloadLeft=0;
    uint64_t sequence=0;
};
class PulseWeapon {
public:
    bool initialize(const Registry&,EntityId,const Health&,PulseConfig={});
    bool reset(const Registry&);
    // Advance game time, not wall clock. Invalid dt leaves state unchanged.
    WeaponResult advance(const Registry&,const Health&,double dt);
    WeaponReply fire(const Registry&,const Health&,const AimRay&);
    WeaponResult reload(const Registry&,const Health&);
    void cancelReload();
    bool restore(const Registry&,const WeaponState&);
    const WeaponState& state()const{return state_;}
    const PulseConfig& config()const{return config_;}
private:
    const Registry* owner_=nullptr;
    EntityId actor_;
    PulseConfig config_;
    WeaponState state_;
    bool active(const Registry&,const Health&)const;
};
const char* weaponResultName(WeaponResult);
}
