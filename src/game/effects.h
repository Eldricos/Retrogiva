// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "graphics/particles.h"
#include "game/combat.h"
namespace retrogiva::game {
struct EffectStats {uint64_t shots=0,world=0,targets=0,misses=0,enemyPulses=0,deaths=0;};
class Effects {
public:
    // Visual events consume resolved gameplay outcomes, never mutate gameplay.
    bool reset(const assets::StaticScene&,std::string&);
    bool shot(const CombatEvent&,const Position& targetFeet);
    bool enemyPulse(const Position& from,const Position& to);
    bool advance(double dt){return pool_.advance(dt);}
    bool enableEmitters(bool enabled);
    const particles::Pool& pool()const{return pool_;}
    const EffectStats& stats()const{return stats_;}
    size_t emitters()const{return emitters_;}
private:
    particles::Pool pool_{1024,42};
    EffectStats stats_;
    size_t emitters_=0;
    uint64_t lastShot_=0;
    bool trail(const Position&,const Position&,bool enemy);
};
bool validateEffects(const assets::StaticScene&,std::string&);
}
