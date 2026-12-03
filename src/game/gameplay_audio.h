// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "audio/spatial.h"
#include "game/combat.h"
#include "game/inventory.h"
namespace retrogiva::game {
enum class Cue {pulse,world,target,enemy,death,reload,ready,step,door,lift,collect,grant,deny,steam,machine,count};
constexpr size_t cueCount=size_t(Cue::count);
const char* cueName(Cue);
struct AudioStats {std::array<uint64_t,cueCount> events{};uint64_t rejected=0;};
struct AmbientSound {Cue cue;spatial::Source source;};
bool importAudio(const assets::StaticScene&,std::vector<AmbientSound>&,std::string&);
class GameplayAudio {
public:
    explicit GameplayAudio(spatial::Space& s):space_(s){}
    bool setup();
    void reset(const spatial::Listener&,const std::vector<AmbientSound>&);
    void ambient(bool);
    bool ambientEnabled()const{return ambientEnabled_;}
    void cue(Cue,const Position&);
    void shot(const CombatEvent&,const Position& targetFeet);
    void weapon(WeaponResult,const Position&);
    void access(AccessResult,const Position&);
    void mechanism(size_t node,bool elevator,double fraction,const Position&);
    // Establish restored position without treating the discontinuity as movement.
    void seedMechanism(size_t node,double fraction);
    void footsteps(EntityId,const Position&,bool walking,double dt);
    const AudioStats& stats()const{return stats_;}
private:
    struct Motion {double fraction=0;spatial::SoundHandle handle=0;};
    struct Step {EntityId id;double elapsed=0;};
    spatial::Space& space_;
    AudioStats stats_;
    std::vector<AmbientSound> ambient_;
    std::vector<spatial::SoundHandle> loops_;
    std::map<size_t,Motion> mechanisms_;
    std::map<uint32_t,Step> steps_;
    bool ambientEnabled_=true;
    uint64_t lastShot_=0;
};
bool validateGameplayAudio(const assets::StaticScene&,std::string&);
}
