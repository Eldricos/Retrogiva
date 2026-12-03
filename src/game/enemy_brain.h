// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/health.h"
#include "navigation/follower.h"
namespace retrogiva::game {
enum class BrainState { idle, pursuing, searching, returning, attack, blocked, dead };
const char* brainName(BrainState);
struct BrainReport {bool visible=false,attacked=false;HealthEvent damage;};
// Shared logical/visual timeline for the fictional mechanical pulse.
constexpr double attackDuration=1.0,attackCue=.375;
class EnemyBrain {
public:
    bool reset(const Registry&,EntityId,const Position& home,bool refined=false);
    void interruptAttack();
    bool restorePosition(const Position& feet);
    bool attacking()const{return attackTime_>=0;}
    double attackTime()const{return attackTime_;}
    bool advance(Registry&,Health&,EntityId player,const navigation::NavMesh&,const collision::Bvh&,double dt,BrainReport&);
    BrainState state()const{return state_;}
    const navigation::RouteFollower& follower()const{return follower_;}
    float yaw()const{return yaw_;}
private:
    const Registry* owner_=nullptr;
    EntityId id_;
    Position home_{},lastSeen_{};
    navigation::RouteFollower follower_;
    BrainState state_=BrainState::idle;
    double cooldown_=0,memory_=0,replan_=0;
    float yaw_=3.14159265f;
    bool refined_=false;
    double attackTime_=-1;
    bool cueSent_=false;
    size_t navRevision_=0;
};
}
